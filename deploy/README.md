# Server side: Prometheus and node_exporter

The display needs nothing special on the server. Any Prometheus works if:

1. **node_exporter runs on every machine** you want on the display (port 9100).
2. **Prometheus scrapes them all in one job.** The job's name goes into
   the display setting `prom_job`.
3. **The display can reach Prometheus' HTTP API** from your LAN
   (`http://prom_host:prom_port/api/v1/query`). No login or HTTPS is
   supported yet, so see [Keeping Prometheus private](#keeping-prometheus-private).
4. **The scrape interval is at most a quarter of `rate_window`.**
   For example, use `"2m"` for a 30 s interval or `"1m"` for 15 s.

Optional, but recommended: the display should be able to reach each machine
on port 9100 directly. When Prometheus is down, it uses that to keep
up/down status and alerts working.

Pick the setup that matches yours:

| Setup | Folder | `prom_job` | `prom_host` / `prom_port` |
|---|---|---|---|
| A. Docker Compose on one machine | [`docker-compose/`](docker-compose/) | `node` | that machine's IP, `9090` |
| B. Kubernetes (kube-prometheus-stack) | [`kubernetes/`](kubernetes/kube-prometheus-stack/) | `node-exporter` | LoadBalancer IP and `9090`, or a node IP and `30090` |
| C. Prometheus you already run | (none, see below) | your job's `job_name` | your Prometheus |

After setting it up, open `http://prom_host:prom_port/targets` and check
that every machine is **UP**. The `instance` values shown there are what
the display setting `nodes` uses.

---

## A. Docker Compose

On the Linux machine that should run Prometheus:

```sh
cd deploy/docker-compose
# edit prometheus.yml: one "ip:9100" line per machine
docker compose up -d
```

This also starts node_exporter for that machine. On every other machine,
install node_exporter in one of these ways:

- Debian, Ubuntu or Proxmox VE: `apt install prometheus-node-exporter`
- Other Linux distributions: the `prometheus-node-exporter` or
  `node_exporter` package
- Docker: copy the `node-exporter` service from `docker-compose.yml`

**Adding a machine:** install node_exporter on it, add `ip:9100` to
`prometheus.yml`, then run `docker compose restart prometheus`.

## B. Kubernetes (kube-prometheus-stack)

The chart already runs node_exporter on every node, as a DaemonSet on the
host network. The only things to set are how the display reaches Prometheus
and the scrape interval. Both are in
[`kube-prometheus-stack/values.yaml`](kubernetes/kube-prometheus-stack/values.yaml),
so read it first.

**With plain Helm:**

```sh
helm repo add prometheus-community https://prometheus-community.github.io/helm-charts
helm upgrade --install kube-prometheus-stack prometheus-community/kube-prometheus-stack \
  --namespace monitoring --create-namespace \
  --version 96.0.0 \
  -f deploy/kubernetes/kube-prometheus-stack/values.yaml
```

**With Flux:** copy `deploy/kubernetes/kube-prometheus-stack/` into your
GitOps repo and add it to a Kustomization's `resources`. It contains the
namespace, HelmRepository and HelmRelease, and generates a ConfigMap from
`values.yaml`. The ConfigMap is watched, so editing `values.yaml` triggers a
reconcile.

**Already running kube-prometheus-stack?** You don't need to change anything
except making Prometheus reachable from the LAN (LoadBalancer or NodePort,
see `values.yaml`). Then set `prom_job` to `node-exporter`.

**Machines outside the cluster** (NAS, router, a Proxmox host): run
node_exporter on them and add them with `additionalScrapeConfigs` under the
same job name `node-exporter`. There is a commented example in `values.yaml`.

## C. Prometheus you already run

Point the display at it: set `prom_host`, `prom_port`, and set `prom_job`
to the `job_name` that scrapes node_exporter. If your machines are spread
over several jobs, add one job that lists them all, or relabel them to a
common `job` label.

## Checking the result

All of these should return one result per machine:

```
http://prom_host:prom_port/api/v1/query?query=up{job="prom_job"}
http://prom_host:prom_port/api/v1/query?query=node_load1{job="prom_job"}
```

If the display shows "no nodes found - check prom_job", the first query
returns nothing.

## Keeping Prometheus private

The display reads Prometheus without a login, so Prometheus has to answer
anyone on your LAN. Anyone there can then read all your metrics. With the
admin or lifecycle endpoints turned on, they can also delete data or stop
Prometheus, and a web page you visit can send such a request through your
browser. Some ways to narrow that down:

- **Everywhere:** leave `--web.enable-lifecycle` and the admin API
  (`--web.enable-admin-api`) off. Reload the configuration with a `SIGHUP`
  instead. The examples here do that.
- **Docker Compose:** put a read-only proxy in front of Prometheus. It only
  passes on what the display asks for (`GET` on `/api/v1/query` and
  `/api/v1/query_range`), and Prometheus itself listens only on the machine:

  ```sh
  docker compose -f docker-compose.yml -f docker-compose.proxy.yml up -d
  ```

  Then set `prom_port` to `9091` on the display. The web UI and `/targets`
  are on `http://localhost:9090` on that machine only. See
  [`docker-compose.proxy.yml`](docker-compose/docker-compose.proxy.yml) and
  the [`Caddyfile`](docker-compose/Caddyfile).
- **Kubernetes:** a NetworkPolicy that lets only the display's IP in:
  [`networkpolicy.yaml`](kubernetes/kube-prometheus-stack/networkpolicy.yaml)
  (untested, read its notes first).
- **Prometheus you already run:** a firewall rule on the Prometheus host
  that lets the display's IP (and your own machines) reach the port does
  the same job. Give the display a fixed IP for that (`static_ip`, or a
  DHCP reservation on your router).

Any of these still sends metrics unencrypted over your LAN.
