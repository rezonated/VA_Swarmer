# Copyright (c) 2026 Vanan Andreas.
"""Runs the engine's ws_relay.py on asyncio's selector event loop.

On Windows, asyncio's default proactor event loop stops reading a UDP socket after the socket's first ConnectionResetError
(CPython 3.11, _ProactorDatagramTransport._loop_reading). Windows raises that error after a datagram reaches a closed port.
A browser client that follows a host's restart sends its first handshake datagrams while the host reloads the map and its
port is closed, so the relay then forwards the browser's datagrams but never the host's replies, and the join times out.
The selector event loop reports the error and keeps reading.

  python -I ws_relay_selector.py <path to ws_relay.py> [ws_relay.py arguments]
"""

import asyncio
import importlib.util
import sys


def main() -> int:
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    spec = importlib.util.spec_from_file_location("ws_relay", sys.argv[1])
    relay = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(relay)
    if sys.platform == "win32":
        asyncio.set_event_loop_policy(asyncio.WindowsSelectorEventLoopPolicy())
    try:
        return asyncio.run(relay.main(sys.argv[2:]))
    except KeyboardInterrupt:
        return 0


if __name__ == "__main__":
    sys.exit(main())
