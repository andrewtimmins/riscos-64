#!/usr/bin/env python3
# Copyright 2026 RISC OS Developments Ltd
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
"""mockcaldav: a small CalDAV server for c.caldav's tests (plain HTTP).

  mockcaldav.py PORT [ICSDIR]

User andy, password secret.  /.well-known/caldav redirects to /dav/;
/dav/ names the principal /dav/principals/andy/, whose home is
/dav/calendars/andy/ with three calendars: personal (google.ics),
work (outlook.ics) and holidays (read only, empty).  PROPFIND, REPORT
(calendar-query: everything; sync-collection with tokens; multiget),
GET, PUT (If-Match, If-None-Match) and DELETE; keep-alive; REPORT
answers are chunked, the rest have Content-Length.
"""
import base64, os, re, sys
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from xml.sax.saxutils import escape

HERE = os.path.dirname(os.path.realpath(__file__))
ICS = sys.argv[2] if len(sys.argv) > 2 else os.path.join(HERE, 'ics')
HOME = '/dav/calendars/andy/'
CALS = {
    'personal': {'name': 'Personal', 'colour': '#1F5FC4FF', 'ro': False},
    'work': {'name': 'Work', 'colour': '#1A7F37', 'ro': False},
    'holidays': {'name': 'UK bank holidays', 'colour': '#C82828', 'ro': True},
}
objs = {}          # path: (etag, data)
log = []           # (token number, path) for every change
serial = [1]


def change(path):
    serial[0] += 1
    log.append((serial[0], path))


def load():
    def one(cal, fn, strip_method=False):
        t = open(os.path.join(ICS, fn), encoding='utf-8').read()
        if strip_method:
            t = re.sub(r'METHOD:[A-Z]+\r?\n', '', t)
        objs[HOME + cal + '/' + fn] = ('"e1"', t)
    one('personal', 'google.ics')
    one('work', 'outlook.ics', True)


DAV = 'xmlns:D="DAV:" xmlns:C="urn:ietf:params:xml:ns:caldav" xmlns:CS="http://calendarserver.org/ns/" xmlns:A="http://apple.com/ns/ical/"'


def resp(href, props, status='HTTP/1.1 200 OK'):
    return '<D:response><D:href>%s</D:href><D:propstat><D:prop>%s</D:prop><D:status>%s</D:status></D:propstat></D:response>' % (
        escape(href), props, status)


class H(BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'

    def log_message(self, *a):
        pass

    def send(self, code, body=b'', ctype='application/xml; charset=utf-8', headers=(), chunked=False):
        if isinstance(body, str):
            body = body.encode('utf-8')
        self.send_response(code)
        for k, v in headers:
            self.send_header(k, v)
        if body:
            self.send_header('Content-Type', ctype)
        if chunked:
            self.send_header('Transfer-Encoding', 'chunked')
            self.end_headers()
            for i in range(0, len(body), 700):
                part = body[i:i + 700]
                self.wfile.write(b'%x\r\n%s\r\n' % (len(part), part))
            self.wfile.write(b'0\r\n\r\n')
        else:
            self.send_header('Content-Length', str(len(body)))
            self.end_headers()
            self.wfile.write(body)

    def body(self):
        n = int(self.headers.get('Content-Length') or 0)
        return self.rfile.read(n).decode('utf-8') if n else ''

    def authed(self):
        a = self.headers.get('Authorization', '')
        # andy for c.caldav's tests; test for c.calevent's (QEMU)
        if a in ('Basic ' + base64.b64encode(b'andy:secret').decode(),
                 'Basic ' + base64.b64encode(b'test:secret').decode()):
            return True
        self.body()
        self.send(401, 'no', 'text/plain', [('WWW-Authenticate', 'Basic realm="mock"')])
        return False

    def multistatus(self, parts, extra='', chunked=False):
        self.send(207, '<?xml version="1.0" encoding="utf-8"?>\n<D:multistatus %s>%s%s</D:multistatus>' % (DAV, ''.join(parts), extra),
                  chunked=chunked)

    def do_PROPFIND(self):
        if not self.authed():
            return
        b = self.body()
        p = self.path
        if p.startswith('/.well-known/caldav'):
            return self.send(301, '', headers=[('Location', '/dav/')])
        if p == '/dav/':
            return self.multistatus([resp(p, '<D:current-user-principal><D:href>/dav/principals/andy/</D:href></D:current-user-principal>')])
        if p == '/dav/principals/andy/':
            return self.multistatus([resp(p, '<C:calendar-home-set><D:href>%s</D:href></C:calendar-home-set>' % HOME)])
        if p == HOME:
            parts = [resp(HOME, '<D:resourcetype><D:collection/></D:resourcetype><D:displayname>andy</D:displayname>')]
            for k, c in CALS.items():
                priv = '<D:privilege><D:read/></D:privilege>' + ('' if c['ro'] else '<D:privilege><D:write/></D:privilege>')
                parts.append(resp(HOME + k + '/',
                                  '<D:resourcetype><D:collection/><C:calendar/></D:resourcetype><D:displayname>%s</D:displayname>'
                                  '<A:calendar-color>%s</A:calendar-color><CS:getctag>c%d</CS:getctag><D:sync-token>http://mock/t%d</D:sync-token>'
                                  '<C:supported-calendar-component-set><C:comp name="VEVENT"/></C:supported-calendar-component-set>'
                                  '<D:current-user-privilege-set>%s</D:current-user-privilege-set>' % (
                                      escape(c['name']), c['colour'], serial[0], serial[0], priv)))
            return self.multistatus(parts)
        self.send(404, 'no', 'text/plain')

    def do_REPORT(self):
        if not self.authed():
            return
        b = self.body()
        cal = self.path
        if 'sync-collection' in b:
            tok = re.search(r'<[^>]*sync-token>([^<]*)<', b).group(1)
            if tok == '':
                since = 0
            else:
                m = re.match(r'http://mock/t(\d+)$', tok)
                if not m or int(m.group(1)) > serial[0]:
                    return self.send(403, '<?xml version="1.0"?><D:error xmlns:D="DAV:"><D:valid-sync-token/></D:error>')
                since = int(m.group(1))
            changed = {p for (n, p) in log if n > since and p.startswith(cal)} if since else {p for p in objs if p.startswith(cal)}
            parts = []
            for p in sorted(changed):
                if p in objs:
                    parts.append(resp(p, '<D:getetag>%s</D:getetag>' % escape(objs[p][0])))
                else:
                    parts.append('<D:response><D:href>%s</D:href><D:status>HTTP/1.1 404 Not Found</D:status></D:response>' % escape(p))
            return self.multistatus(parts, '<D:sync-token>http://mock/t%d</D:sync-token>' % serial[0], chunked=True)
        if 'calendar-multiget' in b:
            hrefs = re.findall(r'<[^>]*href>([^<]*)<', b)
        else:
            hrefs = [p for p in sorted(objs) if p.startswith(cal)]
        parts = [resp(h, '<D:getetag>%s</D:getetag><C:calendar-data>%s</C:calendar-data>' % (escape(objs[h][0]), escape(objs[h][1])))
                 for h in hrefs if h in objs]
        self.multistatus(parts, chunked=True)

    def do_GET(self):
        if not self.authed():
            return
        if self.path in objs:
            e, d = objs[self.path]
            return self.send(200, d, 'text/calendar; charset=utf-8', [('ETag', e)])
        self.send(404, 'no', 'text/plain')

    def do_PUT(self):
        if not self.authed():
            return
        d = self.body()
        p = self.path
        cal = p[len(HOME):].split('/')[0]
        if cal in CALS and CALS[cal]['ro']:
            return self.send(403, 'read only', 'text/plain')
        if self.headers.get('If-None-Match') == '*' and p in objs:
            return self.send(412, 'exists', 'text/plain')
        im = self.headers.get('If-Match')
        if im is not None and (p not in objs or objs[p][0] != im):
            return self.send(412, 'changed', 'text/plain')
        new = p not in objs
        etag = '"e%d"' % (serial[0] + 1)
        objs[p] = (etag, d)
        change(p)
        m = re.search(r'^SUMMARY[^:]*:(.*)$', d, re.M)
        print('PUT %s If-Match=%s If-None-Match=%s -> %d %s SUMMARY=%s' % (p, im, self.headers.get('If-None-Match'),
              201 if new else 204, etag, m.group(1).strip() if m else ''), flush=True)
        self.send(201 if new else 204, '', headers=[('ETag', etag)])

    def do_DELETE(self):
        if not self.authed():
            return
        p = self.path
        im = self.headers.get('If-Match')
        if p not in objs:
            return self.send(404, 'no', 'text/plain')
        if im is not None and objs[p][0] != im:
            return self.send(412, 'changed', 'text/plain')
        del objs[p]
        change(p)
        print('DELETE %s If-Match=%s -> 204' % (p, im), flush=True)
        self.send(204)


if __name__ == '__main__':
    load()
    port = int(sys.argv[1])
    srv = ThreadingHTTPServer(('0.0.0.0', port), H)
    print('mockcaldav on port %d' % port, flush=True)
    srv.serve_forever()
