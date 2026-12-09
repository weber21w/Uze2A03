import binascii
import sys,threading,socket,struct,time,json,subprocess,ctypes,tempfile,shutil,argparse,os
from pathlib import Path
parser=argparse.ArgumentParser();parser.add_argument('name');parser.add_argument('--project',type=Path);parser.add_argument('--server-tree',type=Path,required=True);parser.add_argument('--emulator',type=Path,required=True);parser.add_argument('--cancel',choices=['connect','browse','download']);parser.add_argument('--corrupt',action='store_true');parser.add_argument('--keyboard',action='store_true');parser.add_argument('--legacy',action='store_true');parser.add_argument('--sd-subdir',action='store_true');args=parser.parse_args()
name=args.name;folder_name='Uze2A03Mixer'if name=='Uze2A03'else name
project=(args.project or Path(__file__).resolve().parents[2]).resolve()
server_tree=args.server_tree.resolve()
sys.path.insert(0,str(server_tree/'uzenet-unfs/tests'));from test_service import Service,indexer
Service.setUpClass();fixture=Service();fixture.setUp();shutil.rmtree(fixture.root);fixture.root.mkdir()
uze=(project/'default'/f'{name}.uze').read_bytes();payload=bytearray(uze[61952:]);base=0 if name=='UzeMOD'else 4096 if name in ('UzeVBP','UzeWSP')else 1024
if name=='UzePOKEY':
 for i in range(256):
  entry=payload[512+i*40:512+(i+1)*40]
  if entry[0]==1:
   off,size=struct.unpack_from('<II',entry,20);payload=payload[off:off+size];break
if name=='UzeMOD':payload[:20]=b'NETWORK DREAM DEMO!!'
else:
 gd3_rel=struct.unpack_from('<I',payload,0x14)[0]
 if gd3_rel:
  off=0x14+gd3_rel;fields=payload[off+12:].decode('utf-16le',errors='replace').split('\0')[:11]
 else:off=len(payload);fields=['']*11
 fields[0]='NETWORK '+(fields[0]or'POKEY SAP');fields[6]='Alice'
 raw=('\0'.join(fields)+'\0').encode('utf-16le')
 payload=payload[:off]+b'Gd3 '+struct.pack('<II',0x100,len(raw))+raw
 struct.pack_into('<I',payload,0x14,off-0x14)
 if args.cancel=='download' and len(payload)<8192:payload+=bytes(8192-len(payload))
 struct.pack_into('<I',payload,4,len(payload)-4)
ext='mod'if name=='UzeMOD'else'vgm';filename='network.'+ext
(fixture.root/filename).write_bytes(payload)
meta=Path(fixture.case.name)/'network.csv';meta.write_text('path,title,author,collection,tags\n'+filename+',Network Demo,Alice,Player Tests,test\n')
mounts={'UzeMOD':'/music/mod','UzePSG':'/music/vgm/psg','UzeGBP':'/music/vgm/gb','UzeWSP':'/music/vgm/ws','UzeVBP':'/music/vgm/vb','UzePOKEY':'/music/vgm/pokey','Uze2A03':'/music/vgm/nes'}
fixture.config={'exports':[{'mount':mounts[name],'root':str(fixture.root),'members':True,'metadata_csv':str(meta),'extensions':['.'+ext]}]};indexer.build(fixture.config,fixture.db)
listener=socket.socket();listener.bind(('127.0.0.1',0));listener.listen();port=listener.getsockname()[1];log=[];corrupted=[False]
def bridge():
 c,_=listener.accept();c.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1);state='raw';line=bytearray();plus=0;probe=bytearray();packet=bytearray();left=None
 try:
  while True:
   raw=c.recv(1)
   if not raw:break
   byte=raw[0]
   if state=='at':
    line.append(byte)
    if byte==10:
     text=bytes(line).strip();line.clear();log.append(text.decode(errors='replace'));c.sendall(b'\r\nOK\r\n'+(b'>'if text==b'AT+CIPSEND'else b''))
     if text==b'AT+CIPSEND':state='raw'
    continue
   if probe:
    probe.append(byte)
    if len(probe)==14:c.sendall(b'6\x00\xff');log.append(('identify',bytes(probe[1:9])));probe.clear()
    continue
   if left is not None:
    if left<0:left=byte;packet.clear();continue
    packet.append(byte)
    if len(packet)==left:
     out=ctypes.create_string_buffer(96);n=fixture.lib.request(fixture.s,42,0,1,str(fixture.db).encode(),bytes(packet),len(packet),out);response=bytearray(out.raw[:n]);
     if args.legacy and packet[0]==3 and len(packet)==23+packet[16]:
      response=bytearray(packet[:8]);response[4]=6;response+=struct.pack('<H',binascii.crc_hqx(response,0));n=len(response)
     log.append((packet[0],response[4],time.monotonic()))
     if packet[0]==5 and args.corrupt and not corrupted[0]:response[-1]^=1;corrupted[0]=True
     c.sendall(bytes([250,n])+response);left=None
    continue
   if byte==43:
    plus+=1
    if plus==3:state='at';plus=0
    continue
   plus=0
   if byte==55:
    if args.cancel!='connect':c.sendall(b'8')
   elif byte==32:probe=bytearray([byte])
   elif byte==250:left=-1
 except(ConnectionResetError,OSError):pass
 finally:c.close()
threading.Thread(target=bridge,daemon=True).start()
d=Path(tempfile.mkdtemp(prefix=name.lower()+'-network-'));shutil.copy(project/'default'/f'{name}.uze',d/(name.upper()+'.UZE'));(d/'config.cfg').write_text('SpiRamPagesMode=3\nSdTimingPreset=3\nScreenshotXWidth=320\nScreenshotYScale=2\n')
with socket.socket()as free:free.bind(('127.0.0.1',0));apiport=free.getsockname()[1]
with(d/'emulator.log').open('w')as output:
 proc=subprocess.Popen([str(args.emulator.resolve()),'--headless','--paused','--api-port',str(apiport),'--config',str(d/'config.cfg'),str(d/(name.upper()+'.UZE'))],cwd=d,stdout=output,stderr=output)
 try:
  until=time.monotonic()+5
  while True:
   try:s=socket.create_connection(('127.0.0.1',apiport));break
   except ConnectionRefusedError:
    assert time.monotonic()<until;time.sleep(.03)
  s.settimeout(30);f=s.makefile('rb');f.readline()
  def cmd(text):
   s.sendall((text+'\n').encode())
   while True:
    r=json.loads(f.readline())
    if'event'not in r:
     assert r.get('ok'),(text,r);return r
  symbols={}
  for line in subprocess.check_output(['avr-nm','-n',str(project/'default'/f'{name}.elf')],text=True).splitlines():
   values=line.split()
   if len(values)==3:symbols[values[2].split('.lto_priv.')[0]]=int(values[0],16)&65535
  def read(addr,n=1,region='SRAM'):return cmd(f'READ_MEM {region} {symbols.get(addr,addr)} {n}')['values']
  def write(addr,data):cmd('WRITE_MEM SRAM '+str(symbols.get(addr,addr))+' '+' '.join(map(str,data)))
  def run(n):
   cmd('RUN_FRAMES '+str(n));until=time.monotonic()+n/30+15
   while not cmd('GET_STATE')['paused']:
    assert time.monotonic()<until;time.sleep(.04)
  def type_key(value):write(symbols['player_keyboard']+2,[value]);run(3)
  def cancel():
   if args.keyboard:
    cmd('SET_INPUT 0 0 2');type_key(27)
   else:cmd('SET_INPUT 0 1 2')
  for text in ['SERIAL_SET ROUTE 0','SERIAL_SET TCP_HOST 127.0.0.1',f'SERIAL_SET TCP_PORT {port}','SERIAL_SET TCP_MODE 0','SERIAL_SET ROUTE 5']:cmd(text)
  run(700)
  assert int.from_bytes(bytes(read('detected_ram',4)),'little')==131072
  before=read('play_state')[0]
  if name!='UzePOKEY':assert before&2,('bundled startup failed',name,before,d)
  write('ptime_sec',[30]);write('sprites',[144,8]);cmd('SET_INPUT 0 0 2');run(2);cmd('SET_INPUT 0 2 2');run(3);cmd('SET_INPUT 0 0 2');run(4)
  if args.sd_subdir:
   assert name=='UzeVBP'
   cmd('WRITE_MEM SPIRAM 130560 '+' '.join(map(str,b'/SUBDIR\0')))
  cmd('SET_INPUT 0 2048 2')
  if args.cancel=='connect':
   run(100);cancel();run(180)
   assert read('play_state')[0]&3==before&3
   assert read('ptime_sec')[0]>=30
   print('PASS',name,'cancel connect',d,flush=True);cmd('QUIT');sys.exit(0)
  run(350);cmd('SET_INPUT 0 0 2');run(3)
  arena=int.from_bytes(bytes(read('player_network_work',2)),'little');query_offset=389 if name=='UzeMOD'else 154;count_offset=478 if name=='UzeMOD'else 243
  cmd('SCREENSHOT '+str(d/'browser.png'))
  assert read(arena+count_offset)[0]==1,(name,'browser count',read(arena+count_offset),log[-10:],d)
  if args.cancel=='browse':
   cancel();run(180);assert read('play_state')[0]&3==before&3;assert read('ptime_sec')[0]>=30
   print('PASS',name,'cancel browse',d,flush=True);cmd('QUIT');sys.exit(0)
  if args.keyboard:
   # Decoder/wire behavior is tested separately by player_input_integration.py.
   # Inject decoded events here to exercise the editor through the real UI.
   type_key(ord('s'))
   for value in b'AUTHOR:ALX':type_key(value)
   type_key(8);type_key(ord('I'));type_key(13);run(60)
   assert bytes(read(arena+query_offset,11)).split(b'\0')[0]==b'AUTHOR:ALI'
   # Escape must restore the previously accepted query, not the partial edit.
   type_key(ord('s'));type_key(ord('Z'));type_key(27);run(60)
   assert bytes(read(arena+query_offset,11)).split(b'\0')[0]==b'AUTHOR:ALI'
  else:
   cmd('SET_INPUT 0 512 2');run(5);write(arena+query_offset,list(b'AUTHOR:ALI\0'));cmd('SET_INPUT 0 8 2');run(60);cmd('SET_INPUT 0 0 2');run(2)
  assert read(arena+count_offset)[0]==1,(log[-10:],d)
  cmd('SET_INPUT 0 256 2')
  if args.cancel=='download':
   run(12);assert read(symbols['player_network_result']+4)==[1],('not dirty yet',d)
   cancel();run(200)
   assert read(symbols['player_network_result']+5)==[0]
   cmd('SCREENSHOT '+str(d/'fallback.png'))
   assert read('play_state')[0]&2,('no fallback',read('play_state'),d)
   print('PASS',name,'cancel partial download and bundled fallback',d,flush=True);cmd('QUIT');sys.exit(0)
  run(max(180,int(len(payload)/20)+240));cmd('SET_INPUT 0 0 2');run(30)
  result=read('player_network_result',7);cmd('SCREENSHOT '+str(d/'playing.png'))
  assert result[5]==1 and read('play_state')[0]&2,(name,result,read('play_state'),log[-12:],d)
  actual=bytearray()
  for off in range(0,len(payload),128):actual.extend(read(base+off,min(128,len(payload)-off),'SPIRAM'))
  assert actual==payload,(name,'SPI bytes mismatch',d)
  if args.corrupt:assert corrupted[0]
  if args.legacy:assert any(isinstance(e,tuple)and e[:2]==(3,6)for e in log)
  reads=[entry[2]for entry in log if isinstance(entry,tuple)and len(entry)==3 and entry[0]==5]
  rate=len(payload)/(reads[-1]-reads[0])if len(reads)>1 else 0
  print('PASS',name,'download/search/checksums/playback',len(payload),'bytes,',round(rate),'bytes/sec,',d,flush=True)
  cmd('QUIT')
 finally:
  try:proc.wait(timeout=3)
  except subprocess.TimeoutExpired:proc.terminate();proc.wait(timeout=3)
  fixture.tearDown();Service.tearDownClass()
