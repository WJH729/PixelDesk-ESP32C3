"""Local UI smoke-test fixture, not an ESP32 emulator. Bound to loopback only."""
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import urlsplit, parse_qs
from email.parser import BytesParser
from email.policy import default
import json
import time
import runpy

ROOT = Path(__file__).resolve().parents[1]
CFG = dict(ssid='', city='Shanghai', lat=31.2304, lon=121.4737, zone='Asia/Shanghai',
           qweatherHost='preview.qweatherapi.com', hasAirKey=True,
           utcOffset=480, width=32, height=8, brightness=20, knobEnabled=True, maxMA=1000,
           columns=True, serpentine=True, flipX=False, flipY=False, grb=True,
           schedule=True, on='07:00', off='23:00', clock=True, date=True,
           weather=True, humidity=True, airQuality=True, art=True, mode='auto', pageSeconds=10, scrollMs=70,
           text='HELLO!', color='#58d6ff', clockColor='#ffffff', theme='miku',
           rotation=['clock','date','temp','forecast','low','high','humidity','aqi','airlevel','pm25','art'])
ART = b''
POWER = -1
THEME_PREVIEW = None


class Handler(BaseHTTPRequestHandler):
    def send(self, data, kind='application/json', code=200):
        if not isinstance(data, bytes):
            data = json.dumps(data).encode()
        self.send_response(code)
        self.send_header('Content-Type', kind)
        self.send_header('Content-Length', str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def do_GET(self):
        path = urlsplit(self.path).path
        if path == '/':
            return self.send((ROOT / 'web/index.html').read_bytes(), 'text/html; charset=utf-8')
        if path == '/dashboard.css':
            return self.send((ROOT / 'web/dashboard.css').read_bytes(), 'text/css; charset=utf-8')
        if path == '/api/config':
            return self.send(CFG)
        if path == '/api/status':
            return self.send(dict(connected=True, ip='192.168.1.88', ap='PixelDesk-PREVIEW',
                on=POWER != 0, manualPower=POWER, effectiveBrightness=20, heap=180000,minHeap=120000,largestHeapBlock=64000,
                brightnessSource='knob' if CFG['knobEnabled'] else 'web',
                requestedBrightness=20 if CFG['knobEnabled'] else CFG['brightness'], knobPin=34, knobRaw=684,
                panelOK=True, fsOK=True, weatherWorker=True, time='2026-10-18 20:39:42',
                timeValid=True,autoTimeState='ready',refreshPending=False,environmentEnabled=True,
                weatherBusy=False, weather=dict(valid=True,temp=23,low=19,
                high=26,code=2,dailyCode=3,day='2026-10-18',error='',ageSeconds=120,stale=False,
                forecastValid=True,forecastReady=True,forecastTomorrow=False,forecastLabel='今日预报',switchHour=22,
                tomorrow=dict(valid=True,date='2026-10-19',low=18,high=24,code=61),
                humidityValid=True,humidity=65), weatherCardCount=max(1,sum(3 if item=='tomorrow' else 1 for item in CFG['rotation']
                    if item in ('temp','forecast','low','high','humidity','aqi','airlevel','pm25','tomorrow'))),
                airQuality=dict(enabled=CFG['airQuality'],configured=bool(CFG['qweatherHost'] and CFG['hasAirKey']),
                valid=True,stale=False,standard='中国 AQI / HJ 633-2026',indexCode='cn-mee',
                source='和风天气',aqiValid=True,pm25Valid=True,pm10Valid=True,
                aqi=42,level=0,label='优',pm25=12.3,pm10=25.6,error='',ageSeconds=120,
                fetchedAt=int(time.time())-120,attributions='https://developer.qweather.com/attribution.html')))
        if path == '/api/frame':
            global THEME_PREVIEW
            w, h = CFG['width'], CFG['height']
            pixels = bytearray(w*h)
            if POWER != 0:
                concept = ROOT / 'design/miku-theme-v6/render_preview.py'
                if w == 32 and h == 8 and CFG.get('theme') == 'miku' and concept.exists():
                    if THEME_PREVIEW is None:
                        THEME_PREVIEW = runpy.run_path(str(concept))
                    frame = THEME_PREVIEW['clock'](int(time.monotonic()*1000) % 9000)
                    pixels = bytes(((r >> 5) << 5) | ((g >> 5) << 2) | (b >> 6)
                                   for row in frame for r,g,b in row)
                    return self.send(bytes([w,h])+pixels, 'application/octet-stream')
                for y in range(1, 7):
                    for x in range(4, min(w-4, 28)):
                        if (x+y) % 4 == 0:
                            pixels[y*w+x] = 0x5b
            return self.send(bytes([w,h])+pixels, 'application/octet-stream')
        if path == '/api/art' and ART:
            return self.send(ART, 'application/octet-stream')
        return self.send({'message':'No bitmap'}, code=404)

    def do_POST(self):
        global POWER, ART
        path = urlsplit(self.path).path
        data = self.rfile.read(int(self.headers.get('Content-Length', 0)))
        if self.headers.get('X-PixelDesk') != '1':
            return self.send({'message':'Missing test header'}, code=403)
        if path == '/api/art':
            query = parse_qs(urlsplit(self.path).query)
            w, h = int(query['w'][0]), int(query['h'][0])
            msg = BytesParser(policy=default).parsebytes(
                ('Content-Type: '+self.headers['Content-Type']+'\r\nMIME-Version: 1.0\r\n\r\n').encode()+data)
            content = next(msg.iter_parts()).get_payload(decode=True)
            assert len(content) == w*h
            ART = b'PXA1'+w.to_bytes(2,'little')+h.to_bytes(2,'little')+content
        else:
            body = json.loads(data or b'{}')
            if path == '/api/config':
                # Preview simulates key presence only; never retain/log pasted credentials.
                if 'qweatherKey' in body:
                    CFG['hasAirKey'] = bool(body.pop('qweatherKey'))
                CFG.update(body)
                if 'rotation' in body:
                    items = set(CFG['rotation'])
                    CFG.update(clock=bool(items & {'clock','clockfull'}), date='date' in items, art='art' in items,
                               humidity='humidity' in items,
                               weather=bool(items & {'temp','forecast','low','high','humidity','aqi','airlevel','pm25','tomorrow'}),
                               airQuality=bool(items & {'aqi','airlevel','pm25'}))
                preview_log = ROOT / 'build/preview-last-config.json'
                preview_log.parent.mkdir(parents=True, exist_ok=True)
                preview_log.write_text(json.dumps(body))
            if path == '/api/power':
                POWER = {'auto':-1,'on':1,'off':0}[body['state']]
            if path == '/api/storage/format':
                if body.get('confirm') != 'ERASE_ART':
                    return self.send({'message':'Confirmation required'}, code=400)
                ART = b''
        self.send({'ok': True, 'message': 'Preview fixture saved'})

    def log_message(self, *_):
        pass


if __name__ == '__main__':
    print('UI fixture: http://127.0.0.1:8765 (simulated device)', flush=True)
    ThreadingHTTPServer(('127.0.0.1', 8765), Handler).serve_forever()
