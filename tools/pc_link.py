"""STERN OS UART clock sync and PC heartbeat; close PuTTY before opening the port.
python pc_link.py --port COM7 [--once] [--zone Europe/Zurich]
Requires pyserial. Does not install a background task or probe other devices.
"""
import argparse
import datetime
import os
import sys
import time
import serial


def clock_command(zone=None):
    offset = int(datetime.datetime.now().astimezone().utcoffset().total_seconds() // 60)
                                                                             
                                                                         
    zone = zone or os.environ.get('TZ', 'Local')
    if not zone or len(zone) > 39 or any(not (c.isascii() and (c.isalnum() or c in '/_+-')) for c in zone):
        raise ValueError('Use an IANA zone such as Europe/Zurich, or Local.')
    return f'time sync {time.time_ns() // 1_000_000} {offset} {zone}\n'.encode('ascii')


def connect(port):
    connection = serial.Serial(port=None, baudrate=115200, timeout=.1, write_timeout=1)
    connection.dtr = False
    connection.rts = False
    connection.port = port
    connection.open()
    return connection


def run(port, once=False, zone=None):
    connection = None
    try:
        while True:
            try:
                connection = connect(port)
                print(f'Opened {port}; waiting for the clock acknowledgement.', flush=True)
                last_ping = last_sync = -1e9
                pending = False
                deadline = time.monotonic() + 10
                line = bytearray()
                while True:
                    now = time.monotonic()
                    if now - last_ping >= 2:
                        connection.write(b'pc ping\n')
                        last_ping = now
                    if now - last_sync >= (2 if pending else 900):
                        connection.write(clock_command(zone))
                        last_sync = now
                        pending = True
                    for byte in connection.read(512):
                        if byte in (10, 13):
                            reply = bytes(line).decode('ascii', errors='replace').strip()
                            line.clear()
                            if reply.startswith('STERN_TIME_OK '):
                                pending = False
                                print('Clock synchronized: ' + reply[14:], flush=True)
                                if once:
                                    return 0
                            elif reply.startswith('STERN_TIME_ERROR'):
                                print(reply, file=sys.stderr, flush=True)
                        elif len(line) < 512:
                            line.append(byte)
                    if once and now > deadline:
                        print('No clock acknowledgement. Check firmware0.8.13+ and the selected port.', file=sys.stderr)
                        return 1
            except (serial.SerialException, OSError) as error:
                if once:
                    print('Serial connection failed: ' + str(error), file=sys.stderr)
                    return 1
                print(f'{error}; retrying {port} in2seconds.', flush=True)
            finally:
                if connection and connection.is_open:
                    try:
                        connection.write(b'pc bye\n')
                        connection.flush()
                    except (serial.SerialException, OSError):
                        pass
                    connection.close()
            time.sleep(2)
    except KeyboardInterrupt:
        return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--port', required=True, help='Confirmed CH340 port, e.g. COM7')
    parser.add_argument('--once', action='store_true', help='Sync once and exit after acknowledgement')
    parser.add_argument('--zone', help='Optional IANA timezone, e.g. Europe/Zurich')
    args = parser.parse_args()
    return run(args.port, args.once, args.zone)


if __name__ == '__main__':
    raise SystemExit(main())
