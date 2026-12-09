#!/usr/bin/env python3
"""Read-only live UNFS smoke test of a built AVR player in CUzeBox.

An ESP UART/AT shim forwards application bytes unchanged over verified TLS.
No local UNFS server or synthetic file replies are used. Supply an existing
member development certificate; credentials never enter the player or report.
"""
import argparse
import binascii
import hashlib
import json
from pathlib import Path
import select
import shutil
import socket
import ssl
import struct
import subprocess
import tempfile
import threading
import time
import zlib


def crc16(data):
    return binascii.crc_hqx(data, 0)


class LiveLink:
    def __init__(self, args):
        self.args = args
        self.listener = socket.socket()
        self.listener.bind(('127.0.0.1', 0))
        self.listener.listen(1)
        self.port = self.listener.getsockname()[1]
        self.stop = threading.Event()
        self.error = None
        self.requests = {}
        self.queries = []
        self.mount = None
        self.statuses = []
        self.data = bytearray()
        self.received = bytearray()
        self.expected_crc = None
        self.rows = []
        self.complete_queries = set()
        self.capacity = None
        self.thread = threading.Thread(target=self.serve, daemon=True)
        self.thread.start()

    def observe(self, buffer, data, incoming):
        buffer.extend(data)
        while buffer:
            if buffer[0] == 0xfa:
                if len(buffer) < 2 or len(buffer) < buffer[1] + 2:
                    return
                n = buffer[1]
                packet = bytes(buffer[2:2+n])
                del buffer[:2+n]
                assert n >= 10 and crc16(packet[:-2]) == int.from_bytes(packet[-2:], 'little'), 'wire CRC'
                op, seq = packet[0], int.from_bytes(packet[2:4], 'little')
                body = packet[8:-2]
                if incoming:
                    assert seq in self.requests and self.requests[seq][0] == op, 'unmatched live reply'
                    self.statuses.append((op, packet[4]))
                    if packet[4]:
                        continue
                    if op == 3:
                        request = self.requests[seq][1]
                        query = request[9:9+request[8]].decode('ascii')
                        offset = int.from_bytes(request[4:8], 'little')
                        next_row, total = struct.unpack_from('<II', body)
                        if next_row >= total or offset % 6 == 5:
                            self.complete_queries.add(query)
                        if len(body) > 8:
                            self.rows.append(body[18:18+body[17]].decode('ascii', 'replace'))
                    elif op == 4:
                        _, size, self.expected_crc = struct.unpack('<HII', body)
                        self.data = bytearray(size)
                        self.received = bytearray(size)
                    elif op == 5:
                        _, offset, count = struct.unpack_from('<HIB', body)
                        assert len(body) == count + 7 and offset + count <= len(self.data)
                        self.data[offset:offset+count] = body[7:]
                        self.received[offset:offset+count] = b'\1' * count
                else:
                    self.requests[seq] = (op, body)
                    if op == 2:
                        self.mount = body.decode('ascii')
                    elif op == 3:
                        query_len = body[8]
                        self.queries.append(body[9:9+query_len].decode('ascii'))
                        if len(body) == 13 + query_len:
                            self.capacity = struct.unpack_from('<I', body, 9+query_len)[0]
            elif not incoming and buffer[0] == 0x20:
                if len(buffer) < 14:
                    return
                del buffer[:14]
            else:
                del buffer[0]

    def serve(self):
        try:
            client, _ = self.listener.accept()
            with client:
                client.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
                context = ssl.create_default_context(cafile=str(self.args.ca))
                context.load_cert_chain(self.args.cert, self.args.key)
                raw = socket.create_connection((self.args.host, self.args.port), timeout=15)
                raw.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
                with context.wrap_socket(raw, server_hostname=self.args.host) as remote:
                    # Drain SSL itself, including records buffered internally
                    # after the OS socket stopped being readable.
                    remote.setblocking(False)
                    tx, rx, line, wire = bytearray(), bytearray(), bytearray(), bytearray()
                    at_mode, plus = False, 0
                    while not self.stop.is_set():
                        ready, _, _ = select.select([client, remote], [], [], .1)
                        while True:
                            try:
                                data = remote.recv(4096)
                            except ssl.SSLWantReadError:
                                break
                            if not data:
                                raise RuntimeError('live TLS connection closed')
                            self.observe(rx, data, True)
                            client.sendall(data)
                        if client not in ready:
                            continue
                        data = client.recv(4096)
                        if not data:
                            break
                        for byte in data:
                            if at_mode:
                                line.append(byte)
                                if byte == 10:
                                    command = bytes(line).strip()
                                    line.clear()
                                    client.sendall(b'\r\nOK\r\n' + (b'>' if command == b'AT+CIPSEND' else b''))
                                    if command == b'AT+CIPSEND':
                                        at_mode = False
                                continue
                            # Never interpret binary payload/CRC '+' bytes as
                            # an AT escape, even at the end of a UART chunk.
                            if byte == 43 and not wire:
                                plus += 1
                                if plus == 3:
                                    at_mode, plus = True, 0
                                continue
                            wire.extend(b'+' * plus)
                            plus = 0
                            wire.append(byte)
                            length = 14 if wire[0] == 0x20 else 1
                            if wire[0] == 0xfa:
                                if len(wire) < 2:
                                    continue
                                length = wire[1] + 2
                            if len(wire) < length:
                                continue
                            # Coalesce each UART application frame into one
                            # TLS record instead of a record per UART byte.
                            packet = bytes(wire)
                            wire.clear()
                            self.observe(tx, packet, False)
                            remaining = memoryview(packet)
                            while remaining:
                                try:
                                    sent = remote.send(remaining)
                                    assert sent, 'TLS write EOF'
                                    remaining = remaining[sent:]
                                except ssl.SSLWantWriteError:
                                    select.select([], [remote], [], 5)

        except Exception as error:
            if not self.stop.is_set():
                self.error = str(error)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('name', choices=['UzeMOD', 'UzePSG', 'UzeGBP', 'UzeVBP', 'UzeWSP', 'UzePOKEY', 'Uze2A03'])
    parser.add_argument('--project', type=Path, required=True)
    parser.add_argument('--emulator', type=Path, required=True)
    parser.add_argument('--cert', type=Path, required=True)
    parser.add_argument('--key', type=Path, required=True)
    parser.add_argument('--ca', type=Path, required=True)
    parser.add_argument('--host', default='uzenet.us')
    parser.add_argument('--port', type=int, default=34567)
    parser.add_argument('--query', required=True, help='Search selecting compatible live files')
    parser.add_argument('--expected-count', type=int, default=1, help='Expected first-page matches')
    parser.add_argument('--result-index', type=int, default=0, help='Zero-based row to choose with the keyboard')
    args = parser.parse_args()
    assert 0 < len(args.query) <= 40 and args.query.isascii()
    assert 1 <= args.expected_count <= 6
    assert 0 <= args.result_index < args.expected_count
    project = args.project.resolve()
    symbols = {}
    for line in subprocess.check_output(['avr-nm', str(project/'default'/f'{args.name}.elf')], text=True).splitlines():
        fields = line.split()
        if len(fields) == 3:
            symbols[fields[2].split('.lto_priv.')[0]] = int(fields[0], 16) & 65535
    work = Path(tempfile.mkdtemp(prefix=args.name.lower()+'-live-unfs-'))
    shutil.copy2(project/'default'/f'{args.name}.uze', work/(args.name.upper()+'.UZE'))
    (work/'config.cfg').write_text('SpiRamPagesMode=3\nSdTimingPreset=3\nScreenshotXWidth=320\nScreenshotYScale=2\n')
    with socket.socket() as free:
        free.bind(('127.0.0.1', 0))
        api_port = free.getsockname()[1]
    link = LiveLink(args)
    with (work/'emulator.log').open('w') as output:
        process = subprocess.Popen([str(args.emulator.resolve()), '--headless', '--paused', '--api-port', str(api_port), '--config', str(work/'config.cfg'), str(work/(args.name.upper()+'.UZE'))], cwd=work, stdout=output, stderr=output)
    try:
        deadline = time.monotonic() + 10
        while True:
            try:
                api = socket.create_connection(('127.0.0.1', api_port))
                break
            except ConnectionRefusedError:
                assert time.monotonic() < deadline, 'emulator API startup'
                time.sleep(.03)
        api.settimeout(40)
        stream = api.makefile('rb')
        stream.readline()

        def command(text):
            api.sendall((text+'\n').encode())
            while True:
                result = json.loads(stream.readline())
                if 'event' not in result:
                    assert result.get('ok'), (text, result)
                    return result

        def read(address, count=1, region='SRAM'):
            return bytes(command(f'READ_MEM {region} {symbols.get(address,address)} {count}')['values'])

        def write(address, data):
            command('WRITE_MEM SRAM '+str(symbols.get(address,address))+' '+' '.join(map(str,data)))

        def run(frames):
            assert not link.error, link.error
            assert all(status == 0 for _,status in link.statuses), link.statuses[-10:]
            command('RUN_FRAMES '+str(frames))
            deadline = time.monotonic() + frames/30 + 15
            while not command('GET_STATE')['paused']:
                assert not link.error, link.error
                assert time.monotonic() < deadline, 'emulator frame timeout'
                time.sleep(.03)

        def key(value):
            write(symbols['player_keyboard']+2, bytes([value]))
            run(3)

        def wait_until(predicate, frames=1800):
            for _ in range(0, frames, 30):
                if predicate():
                    return
                arena_address = int.from_bytes(read('player_network_work',2),'little')
                if any(op == 4 for op,_ in link.statuses):
                    status = read(arena_address + 101)[0]
                    assert status in (0,255), ('AVR request failed',status)
                run(30)
            raise AssertionError('UI deadline; replies='+str(link.statuses[-10:]))

        for setting in ['ROUTE 0', 'TCP_HOST 127.0.0.1', f'TCP_PORT {link.port}', 'TCP_MODE 0', 'ROUTE 5']:
            command('SERIAL_SET '+setting)
        run(700)
        assert int.from_bytes(read('detected_ram',4),'little') == 131072
        key(ord('o'))
        run(10)
        key(ord('n'))
        wait_until(lambda: '' in link.complete_queries)
        run(6)
        print(args.name, 'live mount/list passed', flush=True)
        assert all(status == 0 for _,status in link.statuses), link.statuses
        arena = int.from_bytes(read('player_network_work',2),'little')
        count_offset = 478 if args.name == 'UzeMOD' else 243
        key(ord('s'))
        for value in args.query.encode('ascii'):
            key(value)
        key(13)
        wait_until(lambda: args.query in link.complete_queries)
        run(6)
        assert read(arena+count_offset)[0] == args.expected_count, ('unexpected search count', read(arena+count_offset)[0], work)
        command('SCREENSHOT '+str(work/'live-search.png'))
        print(args.name, 'typed search passed; downloading', flush=True)
        key(26)  # Up selects the first row even after a multi-result search.
        for _ in range(args.result_index):
            key(28)
        command('SCREENSHOT '+str(work/'live-choice.png'))
        key(13)
        wait_until(lambda: read('player_network_result',7)[5] == 1, 18000)
        wait_until(lambda: read('play_state')[0] & 2)
        assert len(link.data) and all(link.received), 'incomplete live download'
        assert zlib.crc32(link.data) == link.expected_crc, 'live file CRC'
        base = 0 if args.name == 'UzeMOD' else 4096 if args.name in ('UzeVBP','UzeWSP') else 1024
        actual = bytearray()
        for offset in range(0,len(link.data),128):
            actual.extend(read(base+offset,min(128,len(link.data)-offset),'SPIRAM'))
        assert actual == link.data, 'SPI payload differs from live TLS replies'
        if args.name == 'UzeMOD':
            assert link.data[1080:1084] == b'M.K.', 'wrong MOD format'
        else:
            assert link.data[:4] == b'Vgm ', 'wrong VGM format'
        before = read('ptime_sec')[0]
        run(150)
        assert read('ptime_sec')[0] != before, 'playback timer did not advance'
        assert any(value != 128 for value in read('mix_buf',262)), 'silent mixer'
        assert all(status == 0 for _,status in link.statuses), link.statuses[-10:]
        command('SCREENSHOT '+str(work/'live-playing.png'))
        report = dict(player=args.name, server=f'{args.host}:{args.port}', tls_verified=True, mount=link.mount, query=args.query, expected_count=args.expected_count, selected_index=args.result_index, bytes=len(link.data), capacity=link.capacity, crc32=f'{link.expected_crc:08x}', sha256=hashlib.sha256(link.data).hexdigest(), source_rows=sorted(set(link.rows)), checks=['live search','live download','packet CRC16','file CRC32','exact SPI bytes','advancing timer','non-silent mixer'], directory=str(work))
        (work/'report.json').write_text(json.dumps(report,indent=2)+'\n')
        print(json.dumps(report),flush=True)
        command('QUIT')
    except Exception:
        print('Failure evidence:',work, 'live replies:',link.statuses[-12:],flush=True)
        raise
    finally:
        link.stop.set()
        if process.poll() is None:
            process.terminate()
        process.wait(timeout=5)
        link.listener.close()
        link.thread.join(timeout=2)


if __name__ == '__main__':
    main()
