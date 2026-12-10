"""Bounded DNS tests with a policy snapshot and compensating changes."""
import concurrent.futures
import hashlib
import json
import threading
import time
from pathlib import Path

from scripts.build_blocklist import decode
from scripts.hardware_smoke import latency_summary, positive, probe


def expect(hub, route, payload=None, **options):
    timing, body, _ = hub.request(route, payload, **options)
    if timing.get("http") != 200:
        raise RuntimeError(f"{route} {timing.get('http', timing.get('error'))}")
    return body


def query(ip, name, tcp=False):
    started = time.perf_counter()
    sample = probe(ip, name, tcp, time.monotonic() + 2)
    sample["latency_ms"] = round((time.perf_counter() - started) * 1000, 3)
    return sample


def positive_sample(ip, name):
    try:
        return positive(query(ip, name))
    except (OSError, ValueError):
        return False


def staged_queries(ip, name, tcp, expected_rcode, parallel=1, requested=12):
    samples = []
    failures = []
    started = time.perf_counter()
    with concurrent.futures.ThreadPoolExecutor(max_workers=parallel) as pool:
        for offset in range(0, requested, parallel):
            instant = time.monotonic()
            for task in [pool.submit(query, ip, name, tcp) for _ in range(min(parallel, requested - offset))]:
                try:
                    answer = task.result()
                    if answer["rcode"] != expected_rcode or answer["truncated"] or (expected_rcode == 0 and not positive(answer)):
                        raise ValueError("unexpected DNS answer")
                    samples.append(answer)
                except (OSError, ValueError) as error:
                    failures.append({"kind": type(error).__name__, "reason": str(error)})
            if failures:
                break
            time.sleep(max(0, 0.20 - (time.monotonic() - instant)))
    elapsed = time.perf_counter() - started
    return {"expected_rcode": expected_rcode, "parallel_sockets_on_one_client": parallel,
            "completed": len(samples), "requested": requested, "failures": failures,
            "paced_replies_per_second": round(len(samples) / elapsed, 2),
            "latency_ms": latency_summary(samples) if samples else {}}


def load_test_artifact(artifact):
    metadata = json.loads(artifact.with_suffix(artifact.suffix + ".json").read_text(encoding="utf-8"))
    raw = artifact.read_bytes()
    if len(raw) > 65536 or hashlib.sha256(raw).hexdigest() != metadata["sha256"] or len(decode(raw)) != 6005:
        raise ValueError("unexpected TCI1 artifact")
    return raw, metadata


def diagnose_import(hub, artifact, report, backup_path, reauthenticate=None):
    raw, metadata = load_test_artifact(artifact)
    blocklist = expect(hub, "dns/blocklist")
    upstreams = expect(hub, "dns/upstreams")
    stats = expect(hub, "dns/stats")
    backup_path.write_text(json.dumps({"blocklist": blocklist, "upstreams": upstreams, "paused_s": stats["paused_s"]},
                                      indent=2) + "\n", encoding="utf-8")
    upstream = upstreams.get("effective_primary")
    if (not upstream or upstream == hub.address or not stats["listening"] or not stats["enabled"] or stats["paused_s"] or
            blocklist.get("compact_active") or blocklist.get("imported_count") or not blocklist.get("persistent")):
        raise RuntimeError("imports require an enabled unpaused Hub with an empty persistent imported list")
    name = next((value for value in metadata["preview"] if positive_sample(upstream, value) and positive_sample(hub.address, value)), None)
    if not name:
        raise RuntimeError("no positive control rule")
    report["before_psram_free"] = expect(hub, "system/status")["psram_free_bytes"]
    report["before_resources"] = expect(hub, "system/resources")
    report["attempts"] = []
    report["control"] = {"domain": name, "hub_before": query(hub.address, name), "upstream_before": query(upstream, name)}
    try:
        for attempt in range(2):
            with concurrent.futures.ThreadPoolExecutor(max_workers=1) as pool:
                overlap = pool.submit(staged_queries, hub.address, "example.com", False, 0, 1, 8) if attempt == 0 else None
                timing, body, _ = hub.request("dns/blocklist/compact", raw, budget=12, kind="application/octet-stream",
                                               headers={"Origin": f"http://{hub.address}"})
                response = {**timing, "error_code": body.get("error"), "loaded": body.get("imported_count"),
                            "dns_overlap": overlap.result() if overlap else None}
            diagnostic, measured, _ = hub.request("dns/import_metrics")
            response["firmware_scope"] = measured if diagnostic.get("http") == 200 else diagnostic
            report["attempts"].append(response)
            if response["loaded"] == 6005 and expect(hub, "dns/blocklist")["compact_active"]:
                report["import_pass"] = True
                break
            if response.get("http") not in (400, 408):
                break
        if report.get("import_pass"):
            report["control"]["hub_after"] = query(hub.address, name)
            report["control"]["upstream_after"] = query(upstream, name)
            report["after_psram_free"] = expect(hub, "system/status")["psram_free_bytes"]
            report["after_resources"] = expect(hub, "system/resources")
            report["query_log_control"] = [{"domain": row["domain"], "result": row["result"]}
                                          for row in expect(hub, "dns/queries")["items"] if row["domain"] == name]
            if reauthenticate:
                reauthenticate(expect(hub, "system/status")["uptime_s"])
                persisted = expect(hub, "dns/blocklist")
                report["nvs_after_reboot"] = {"count": persisted["imported_count"], "active": persisted["compact_active"],
                                               "hub": query(hub.address, name), "upstream": query(upstream, name)}
        expect(hub, "wifi/scan", {})
        report["dns_while_scanning"] = staged_queries(hub.address, "example.com", False, 0, 2)
    finally:
        try:
            if expect(hub, "dns/blocklist")["compact_active"]:
                expect(hub, "dns/blocklist/rollback", {})
            report["restored"] = expect(hub, "dns/blocklist") == blocklist
            report["control"]["hub_after_cleanup"] = query(hub.address, name)
        except (OSError, RuntimeError, ValueError) as error:
            report["cleanup_error"] = str(error)


def validate(hub, artifact: Path, report, backup_path: Path, reauthenticate=None, *, benchmark=True, upstream_switch=True):
    raw, metadata = load_test_artifact(artifact)
    blocklist = expect(hub, "dns/blocklist")
    upstreams = expect(hub, "dns/upstreams")
    stats = expect(hub, "dns/stats")
    before = {"blocklist": blocklist, "upstreams": upstreams, "paused_s": stats["paused_s"]}
    backup_path.write_text(json.dumps(before, indent=2) + "\n", encoding="utf-8")
    direct = upstreams.get("effective_primary")
    if (not direct or direct == hub.address or not stats["listening"] or not stats["enabled"] or stats["paused_s"] or
            blocklist.get("compact_active") or blocklist.get("imported_count") or not blocklist.get("persistent")):
        raise RuntimeError("requires an enabled unpaused Hub with a persistently empty imported list")
    name, child = "example.com", "www.example.com"
    chosen = next((candidate for candidate in metadata["preview"]
                   if positive_sample(direct, candidate) and positive_sample(hub.address, candidate)), None)
    if not chosen or any(not positive_sample(ip, domain) for ip in (direct, hub.address) for domain in (name, child)):
        raise RuntimeError("positive control samples unavailable")
    if any(row.get("domain") in (name, child) for group in ("allow", "deny") for row in blocklist[group]):
        raise RuntimeError("control names already have administrator rules")

    def compare(label, domain, rcode):
        original = query(direct, domain)
        result = query(hub.address, domain)
        report[label] = {"domain": domain, "upstream": original, "hub": result, "expected_rcode": rcode,
                         "pass": positive(original) and result["rcode"] == rcode and
                         (rcode != 0 or positive(result))}
        if not report[label]["pass"]:
            raise RuntimeError(label)

    def edit(group, domain, mode, add):
        route = "dns/whitelist" if group == "allow" else "dns/blacklist"
        expect(hub, route, {"domain": domain, "mode": mode, "operation": "add" if add else "remove"})

    undo = []
    original_upstreams = {field: upstreams[field] for field in ("source", "primary", "secondary")}
    pending_import = False
    pending_upstream = pending_pause = False
    try:
        if benchmark:
            report["direct_udp"] = staged_queries(direct, name, False, 0)
            report["direct_tcp"] = staged_queries(direct, name, True, 0)
            cold = []
            for _ in range(5):
                expect(hub, "dns/cache/clear", {})
                cold.append(query(hub.address, name))
            report["cold_udp"] = {"samples": cold, "latency_ms": latency_summary(cold)}
        before_hits = expect(hub, "dns/stats")["cache_hits"]
        if benchmark:
            for parallel in (1, 2, 4):
                label = f"warm_udp_{parallel}"
                report[label] = staged_queries(hub.address, name, False, 0, parallel)
                if report[label]["failures"]:
                    report["load_gate"] = f"stopped increasing load after {label} failure"
                    break
            else:
                report["warm_tcp"] = staged_queries(hub.address, name, True, 0)
            if not positive_sample(hub.address, name):
                raise RuntimeError("Hub did not recover after the load stage")
        else:
            query(hub.address, name)
        ttl = query(hub.address, name)["min_ttl"]
        time.sleep(2.1)
        report["cache"] = {"hit_delta": expect(hub, "dns/stats")["cache_hits"] - before_hits,
                           "ttl_before": ttl, "ttl_after": query(hub.address, name)["min_ttl"]}

        undo.append(("deny", name, "exact"))
        edit(*undo[-1], True)
        compare("exact_blacklist", name, 3)
        compare("exact_leaves_child", child, 0)
        if benchmark:
            report["blocked_udp"] = staged_queries(hub.address, name, False, 3)
        edit(*undo[-1], False)
        undo.pop()
        undo.append(("deny", name, "suffix"))
        edit(*undo[-1], True)
        compare("suffix_blacklist", child, 3)
        undo.append(("allow", child, "exact"))
        edit(*undo[-1], True)
        compare("whitelist_precedence", child, 0)
        pending_pause = True
        expect(hub, "dns/pause", {"seconds": 12})
        compare("paused", name, 0)
        expect(hub, "dns/pause", {"seconds": 0})
        pending_pause = False
        compare("resumed", name, 3)
        while undo:
            edit(*undo[-1], False)
            undo.pop()

        if upstream_switch:
            pending_upstream = True
            expect(hub, "dns/upstreams", {"source": "manual", "primary": direct, "secondary": None})
            report["manual_upstream"] = expect(hub, "dns/upstreams")
            compare("manual_upstream_query", name, 0)
            expect(hub, "dns/upstreams", original_upstreams)
            pending_upstream = False
            # DHCP endpoints refresh after the saved source switches back.
            for _ in range(5):
                if expect(hub, "dns/upstreams")["effective_primary"] == direct:
                    break
                time.sleep(0.25)
        else:
            report["manual_upstream"] = {"status": "BLOCKED", "reason": "known V0.2.1 DHCP restore defect"}
        compare("tci_before_import", chosen, 0)
        report["before_import_resources"] = expect(hub, "system/resources")
        report["before_import_psram_free"] = expect(hub, "system/status")["psram_free_bytes"]
        started = time.perf_counter()
        pending_import = True
        with concurrent.futures.ThreadPoolExecutor(max_workers=2) as pool:
            dns = pool.submit(staged_queries, hub.address, name, False, 0, 1, 8)
            import_job = pool.submit(expect, hub, "dns/blocklist/compact", raw, budget=12,
                                     kind="application/octet-stream")
            time.sleep(0.1)
            sample_start = time.perf_counter()
            during, resources, _ = hub.request("system/resources", budget=4)
            report["request_during_import"] = {**during, "overlapped_on_client": not import_job.done(),
                                               "request_offset_ms": round((sample_start - started) * 1000, 3),
                                               "resources": resources}
            result = import_job.result()
            report["imported"] = {"count": result["imported_count"], "compact_active": result["compact_active"],
                                  "elapsed_upper_ms": round((time.perf_counter() - started) * 1000, 3),
                                  "bytes": len(raw), "dns": dns.result()}
        if result["imported_count"] != 6005 or not result["compact_active"]:
            raise RuntimeError("import did not activate 6005 rules")
        report["after_import_resources"] = expect(hub, "system/resources")
        report["after_import_psram_free"] = expect(hub, "system/status")["psram_free_bytes"]
        timing, metrics, _ = hub.request("dns/import_metrics")
        report["scoped_import_metrics"] = metrics if timing.get("http") == 200 else timing
        compare("tci_after_import", chosen, 3)
        report["blocked_count_during"] = expect(hub, "dns/stats")["blocked"]
        report["query_log_control"] = [{"domain": row["domain"], "result": row["result"]}
                                      for row in expect(hub, "dns/queries")["items"] if row["domain"] == chosen]
        expect(hub, "wifi/scan", {})
        report["dns_while_scanning"] = staged_queries(hub.address, name, False, 0, 2)
        if reauthenticate:
            older_uptime = expect(hub, "system/status")["uptime_s"]
            reauthenticate(older_uptime)
            restored_index = expect(hub, "dns/blocklist")
            report["nvs_after_reboot"] = {"count": restored_index["imported_count"],
                                           "active": restored_index["compact_active"],
                                           "uptime_s": expect(hub, "system/status")["uptime_s"]}
            compare("tci_after_reboot", chosen, 3)
    finally:
        errors = []
        for group, domain, mode in reversed(undo):
            try:
                edit(group, domain, mode, False)
            except RuntimeError as error:
                errors.append(str(error))
        cleanup = [route for route, dirty in (("dns/blocklist/rollback", pending_import),
                   ("dns/pause", pending_pause), ("dns/upstreams", pending_upstream)) if dirty]
        payloads = {"dns/blocklist/rollback": {}, "dns/pause": {"seconds": before["paused_s"]},
                    "dns/upstreams": original_upstreams}
        for route in cleanup:
            try:
                expect(hub, route, payloads[route])
            except RuntimeError as error:
                errors.append(str(error))
        try:
            observed = expect(hub, "dns/upstreams")
            report["restored_checks"] = {"blocklist": expect(hub, "dns/blocklist") == blocklist,
                "stored_upstreams": all(observed[name] == value for name, value in original_upstreams.items()),
                "pause": expect(hub, "dns/stats")["paused_s"] == before["paused_s"]}
            report["policy_restored"] = all(report["restored_checks"].values())
        except RuntimeError as error:
            errors.append(str(error))
        report["cleanup_errors"] = errors
