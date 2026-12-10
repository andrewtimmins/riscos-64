#!/usr/bin/env python3
"""A pretend IPP printer for testing ink levels: Get-Printer-Attributes only
(plus Validate-Job).  Levels come from the JSON file given (re-read on every
request), so a test can change them while it runs:
  {"names":["Black","Cyan","Magenta","Yellow"],"colors":["#000000","#00FFFF","#FF00FF","#FFFF00"],
   "levels":[80,45,60,10],"lows":[15,15,15,15],"types":["toner","toner","toner","toner"],
   "reasons":["none"]}
usage: fakeprinter.py PORT levels.json [--usb]   (--usb: speak HTTP on stdin/stdout-free TCP; same thing)"""
import json, struct, sys
from http.server import BaseHTTPRequestHandler, HTTPServer

def attr(tag, name, value):
    return bytes([tag]) + struct.pack('>H', len(name)) + name.encode() + struct.pack('>H', len(value)) + value

def txt(tag, name, vals):
    out = b''
    for i, v in enumerate(vals):
        out += attr(tag, name if i == 0 else '', v.encode())
    return out

def ints(name, vals):
    out = b''
    for i, v in enumerate(vals):
        out += attr(0x21, name if i == 0 else '', struct.pack('>i', v))
    return out

def reply(cfg, req_id):
    b = struct.pack('>BBHI', 2, 0, 0, req_id)
    b += bytes([1]) + txt(0x47, 'attributes-charset', ['utf-8']) + txt(0x48, 'attributes-natural-language', ['en'])
    b += bytes([4])
    b += txt(0x42, 'printer-name', ['Fake Ink Printer'])
    b += txt(0x41, 'printer-make-and-model', ['Fake Ink 5000 Colour Laser'])
    b += txt(0x41, 'printer-info', ['Simulated printer for ink level tests'])
    b += attr(0x23, 'printer-state', struct.pack('>i', 3))
    b += txt(0x44, 'printer-state-reasons', cfg.get('reasons', ['none']))
    b += txt(0x45, 'printer-uri-supported', ['ipp://localhost/ipp/print'])
    b += txt(0x44, 'ipp-versions-supported', ['1.1', '2.0'])
    b += b''.join(attr(0x23, 'operations-supported' if i == 0 else '', struct.pack('>i', op)) for i, op in enumerate([2, 4, 11]))
    b += txt(0x49, 'document-format-supported', ['application/pdf', 'image/urf', 'image/pwg-raster'])
    b += txt(0x44, 'media-supported', ['iso_a4_210x297mm', 'na_letter_8.5x11in'])
    b += txt(0x44, 'media-default', ['iso_a4_210x297mm'])
    b += txt(0x44, 'sides-supported', ['one-sided', 'two-sided-long-edge'])
    b += txt(0x44, 'print-color-mode-supported', ['color', 'monochrome'])
    b += attr(0x22, 'color-supported', b'\x01')
    b += attr(0x33, 'copies-supported', struct.pack('>ii', 1, 99))
    if cfg.get('names'):
        b += txt(0x42, 'marker-names', cfg['names'])
        b += txt(0x44, 'marker-types', cfg.get('types', ['toner'] * len(cfg['names'])))
        if cfg.get('colors'):
            b += txt(0x41, 'marker-colors', cfg['colors'])
        b += ints('marker-levels', cfg['levels'])
        if cfg.get('lows'):
            b += ints('marker-low-levels', cfg['lows'])
    b += bytes([3])
    return b

class H(BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'
    def do_POST(self):
        n = int(self.headers.get('Content-Length', 0))
        body = self.rfile.read(n)
        req_id = struct.unpack('>I', body[4:8])[0] if len(body) >= 8 else 1
        cfg = json.load(open(self.server.cfgfile))
        out = reply(cfg, req_id)
        self.send_response(200)
        self.send_header('Content-Type', 'application/ipp')
        self.send_header('Content-Length', str(len(out)))
        self.end_headers()
        self.wfile.write(out)
        sys.stderr.write('request from %s, %d bytes, Host: %s\n' % (self.client_address[0], n, self.headers.get('Host')))
    def log_message(self, *a): pass

if __name__ == '__main__':
    s = HTTPServer(('0.0.0.0', int(sys.argv[1])), H)
    s.cfgfile = sys.argv[2]
    s.serve_forever()
