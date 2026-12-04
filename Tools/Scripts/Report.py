# Copyright (c) 2026 Vanan Andreas.
"""Reads a bench CSV from Saved/Swarm and prints pass or fail against Goals 2 and 3.

Goal 2: 95 % of frames take 16.7 ms or less, on the host and on each client slot.
Goal 3: each connection's outgoing bytes stay under 80 % of the host's measured upload divided by 3.

  python -I Report.py <capture.csv> --upload-mbps 23.6
"""

import argparse
import csv
import sys

BUDGET_MS = 16.7
MAX_CLIENTS = 3


def percentile(values, fraction):
    if not values:
        return 0.0
    ordered = sorted(values)
    return ordered[min(len(ordered) - 1, int(len(ordered) * fraction))]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("csv")
    parser.add_argument("--upload-mbps", type=float, default=0.0, help="measured host upload in Mbit/s, for the Goal 3 budget")
    args = parser.parse_args()

    metadata = {}
    rows = []
    with open(args.csv, newline="") as handle:
        lines = []
        for line in handle:
            if line.startswith("#"):
                key, _, value = line[1:].strip().partition("=")
                if value:
                    metadata[key.strip()] = value.strip()
            else:
                lines.append(line)
        rows = list(csv.DictReader(lines))
    if not rows:
        print("No frames in", args.csv)
        return 1

    for key in ("Scene", "RHI", "FeatureLevel", "RenderResolution", "BuildConfiguration", "EngineChangelist", "FodderCap"):
        print("%-18s %s" % (key, metadata.get(key, "?")))
    print()

    failed = False
    frames = [float(row["FrameMs"]) for row in rows]
    slow = sum(1 for ms in frames if ms > BUDGET_MS)
    share = 1.0 - slow / len(frames)
    host_pass = share >= 0.95
    failed |= not host_pass
    print("Host     frames %6d  p95 %6.2f ms  within %.1f ms: %5.1f %%  %s" % (
        len(frames), percentile(frames, 0.95), BUDGET_MS, share * 100.0, "PASS" if host_pass else "FAIL"))
    for column, label in (("GameMs", "game"), ("RenderMs", "render"), ("RhiMs", "RHI"), ("GpuMs", "GPU")):
        values = [float(row[column]) for row in rows]
        print("         %-6s p95 %6.2f ms" % (label, percentile(values, 0.95)))

    budget = args.upload_mbps * 1e6 / 8.0 * 0.8 / 3.0 if args.upload_mbps > 0 else 0.0
    for slot in range(1, MAX_CLIENTS + 1):
        reported = sum(int(row["C%dFrames" % slot]) for row in rows)
        if reported == 0:
            continue
        slow = sum(int(row["C%dSlowFrames" % slot]) for row in rows)
        share = 1.0 - slow / reported
        p95s = [float(row["C%dP95Ms" % slot]) for row in rows if int(row["C%dFrames" % slot]) > 0]
        out = [int(row["C%dOutBytesPerSecond" % slot]) for row in rows]
        peak = max(out)
        client_pass = share >= 0.95
        failed |= not client_pass
        line = "Client %d frames %6d  p95 of seconds %6.2f ms  within %.1f ms: %5.1f %%  %s" % (
            slot, reported, percentile(p95s, 0.95), BUDGET_MS, share * 100.0, "PASS" if client_pass else "FAIL")
        print(line)
        if budget:
            bandwidth_pass = peak <= budget
            failed |= not bandwidth_pass
            print("         out bytes/s p95 %8d  peak %8d  budget %8d  %s" % (
                percentile(out, 0.95), peak, budget, "PASS" if bandwidth_pass else "FAIL"))
        else:
            print("         out bytes/s p95 %8d  peak %8d  (no --upload-mbps, no budget check)" % (percentile(out, 0.95), peak))

    print()
    print("RESULT", "FAIL" if failed else "PASS")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
