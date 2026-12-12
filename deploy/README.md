# Server side: Prometheus and node_exporter

The display needs nothing special on the server. Any Prometheus works if:

1. **node_exporter runs on every machine** you want on the display (port 9100).
2. **Prometheus scrapes them all in one job.** The job's name goes into
   `PROM_JOB` in `config.h`.
3. **The display can reach Prometheus' HTTP API** from your LAN
   (`http://PROM_HOST:PROM_PORT/api/v1/query`). No login or HTTPS is
   supported yet.
4. **The scrape interval is at most a quarter of `PROM_RATE_WINDOW`.**
   For example, use `"2m"` for a 30 s interval or `"1m"` for 15 s.

Optional, but recommended: the display should be able to reach each machine
on port 9100 directly. When Prometheus is down, it uses that to keep
up/down status and alerts working.

Pick the setup that matches yours:

| Setup | Folder | `PROM_JOB` | `PROM_HOST` / `PROM_PORT` |
|---|---|---|---|
| A. Docker Compose on one machine | [`docker-compose/`](docker-compose/) | `"node"` | that machine's IP, `9090` |
| B. Kubernetes (kube-prometheus-stack) | [`kubernetes/`](kubernetes/kube-prometheus-stack/) | `"node-exporter"` | LoadBalancer IP and `9090`, or a node IP and `30090` |
| C. Prometheus you already run | (none, see below) | your job's `job_name` | your Prometheus |

After setting it up, open `http://PROM_HOST:PROM_PORT/targets` and check
that every machine is **UP**. The `instance` values shown there are what
`NODE_MAP` in `config.h` uses.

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
see `values.yaml`). Then set `PROM_JOB "node-exporter"`.

**Machines outside the cluster** (NAS, router, a Proxmox host): run
node_exporter on them and add them with `additionalScrapeConfigs` under the
same job name `node-exporter`. There is a commented example in `values.yaml`.

## C. Prometheus you already run

Point the display at it: set `PROM_HOST`, `PROM_PORT`, and set `PROM_JOB`
to the `job_name` that scrapes node_exporter. If your machines are spread
over several jobs, add one job that lists them all, or relabel them to a
common `job` label.

## Checking the result

All of these should return one result per machine:

```
http://PROM_HOST:PROM_PORT/api/v1/query?query=up{job="PROM_JOB"}
http://PROM_HOST:PROM_PORT/api/v1/query?query=node_load1{job="PROM_JOB"}
```

If the display shows "No nodes found - check PROM_JOB", the first query
returns nothing.
