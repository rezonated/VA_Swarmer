# Copyright (c) 2026 Vanan Andreas.
"""Prints S3: bytes per fodder update on one guest connection.

The host's engine CSV has the Iris bytes it wrote for the block carriers (IrisWriteKBytes/SwarmFodder, from the
TypeStatsConfigs entry in DefaultEngine.ini). The client's engine CSV has the fodder updates it received
(VA_SwarmNet/FodderUpdates). Each rate is taken over its own capture, from 5 s after the first nonzero value to the
end, so the two captures do not need to cover the same frames. Run with one client connected: the host value counts
every connection.

  python -I S3.py <host.csv> <client.csv>

Capture with -csvCaptureFrames=N on both processes, and let both captures end before the processes stop.
"""

import csv
import sys

PASS_BYTES = 12.0
SETTLE_SECONDS = 5.0

csv.field_size_limit(1 << 30)


def read(path):
    with open(path, newline="", encoding="utf-8", errors="replace") as handle:
        lines = list(csv.reader(handle))
    # When columns appear during the capture, the full header is the row before the metadata row
    meta = next((k for k, row in enumerate(lines) if row and row[0].startswith("[")), len(lines))
    if meta < len(lines) and lines[meta][0] == "[HasHeaderRowAtEnd]":
        return lines[meta - 1], lines[1 : meta - 1]
    return lines[0], lines[1:meta]


def value(row, index):
    try:
        return float(row[index]) if index < len(row) and row[index] else 0.0
    except ValueError:
        return 0.0


def rate(path, column):
    header, rows = read(path)
    if column not in header:
        sys.exit(f"{path} has no {column} column")
    frame, index = header.index("FrameTime"), header.index(column)
    time, start, total, seconds = 0.0, None, 0.0, 0.0
    for row in rows:
        delta = value(row, frame) / 1000.0
        time += delta
        amount = value(row, index)
        if start is None and amount > 0.0:
            start = time
        if start is not None and time >= start + SETTLE_SECONDS:
            total += amount
            seconds += delta
    if seconds <= 0.0:
        sys.exit(f"{path}: no {column} after the settle time")
    return total / seconds, seconds


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    kilobytes, host_seconds = rate(sys.argv[1], "IrisWriteKBytes/SwarmFodder")
    updates, client_seconds = rate(sys.argv[2], "VA_SwarmNet/FodderUpdates")
    bytes_per_update = kilobytes * 1000.0 / updates
    print(f"Host: {kilobytes:.1f} KB/s to the block carriers over {host_seconds:.1f} s")
    print(f"Client: {updates:.0f} fodder updates/s over {client_seconds:.1f} s")
    outcome = "PASS" if bytes_per_update <= PASS_BYTES else "FAIL"
    print(f"S3: {bytes_per_update:.2f} bytes per fodder update, pass line {PASS_BYTES:.0f}: {outcome}")


if __name__ == "__main__":
    main()
