# Copyright (c) 2026 Vanan Andreas.
"""Prints S3: bytes per fodder update on one guest connection.

The host's engine CSV has the Iris bytes it wrote for the block carriers (IrisWriteKBytes/SwarmFodder, from the
TypeStatsConfigs entry in DefaultEngine.ini). The client's engine CSV has the fodder updates it received
(VA_SwarmNet/FodderUpdates). Both are summed over the same wall clock window: from 5 s after the later of the two first
nonzero values to the end of the shorter capture. The window comes from each CSV's start timestamp, which has a 1 s
resolution. Run with one client connected: the host value counts every connection.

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
    meta = next((k for k, row in enumerate(lines) if row and row[0].startswith("[")), len(lines))
    info = dict(zip(lines[meta][0::2], lines[meta][1::2])) if meta < len(lines) else {}
    if "[starttimestamp]" not in info:
        sys.exit(f"{path} has no start timestamp")
    # When columns appear during the capture, the full header is the row before the metadata row
    if info.get("[HasHeaderRowAtEnd]") == "1":
        return lines[meta - 1], lines[1 : meta - 1], float(info["[starttimestamp]"])
    return lines[0], lines[1:meta], float(info["[starttimestamp]"])


def value(row, index):
    try:
        return float(row[index]) if index < len(row) and row[index] else 0.0
    except ValueError:
        return 0.0


def series(path, column):
    """Returns (end time of the frame in seconds since the epoch, value) for each frame."""
    header, rows, time = read(path)
    if column not in header:
        sys.exit(f"{path} has no {column} column")
    frame, index = header.index("FrameTime"), header.index(column)
    points = []
    for row in rows:
        time += value(row, frame) / 1000.0
        points.append((time, value(row, index)))
    return points


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    host = series(sys.argv[1], "IrisWriteKBytes/SwarmFodder")
    client = series(sys.argv[2], "VA_SwarmNet/FodderUpdates")
    starts = [next((time for time, amount in points if amount > 0.0), None) for points in (host, client)]
    if None in starts:
        sys.exit("A capture has no fodder traffic")
    begin, end = max(starts) + SETTLE_SECONDS, min(host[-1][0], client[-1][0])
    if end <= begin:
        sys.exit("The captures do not overlap after the settle time")
    seconds = end - begin
    kilobytes = sum(amount for time, amount in host if begin < time <= end) / seconds
    updates = sum(amount for time, amount in client if begin < time <= end) / seconds
    bytes_per_update = kilobytes * 1000.0 / updates
    print(f"Window: {seconds:.1f} s")
    print(f"Host: {kilobytes:.1f} KB/s to the block carriers")
    print(f"Client: {updates:.0f} fodder updates/s")
    outcome = "PASS" if bytes_per_update <= PASS_BYTES else "FAIL"
    print(f"S3: {bytes_per_update:.2f} bytes per fodder update, pass line {PASS_BYTES:.0f}: {outcome}")


if __name__ == "__main__":
    main()
