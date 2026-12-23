#!/usr/bin/env python3
"""Fail if a published description differs from branding/messages.json.
Usage: tools/check_messages.py [yei_repo_dir] [yei_vibe_repo_dir]"""
import json, re, sys, html, os
root = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
M = json.load(open(os.path.join(root, 'branding/messages.json')))
bad = []
def check(label, got, want):
    if got != want:
        bad.append('%s\n  is:     %s\n  should: %s' % (label, got, want))
def read(*p):
    return open(os.path.join(*p), encoding='utf-8').read()
def meta(path, name):
    m = re.search(r'<meta (?:name|property)="%s" content="([^"]*)"' % name, read(root, path))
    return html.unescape(m.group(1)) if m else None
for k in ('livenperf', 'yei', 'yei_vibe', 'livenperf_vibe'):
    for f, t in M[k].items():
        limit = 300 if f.startswith('hub') else 160 if f == 'short160' else None
        if limit and len(t) > limit:
            bad.append('%s.%s is %d characters, limit %d' % (k, f, len(t), limit))
hub = json.loads(read(root, 'fmhub.json'))
check('fmhub.json what', hub['what'], M['livenperf']['hub300'])
check('fmhub.json smk37.what', hub['smk37']['what'], M['livenperf']['hub300_smk37'])
for path, key in (('docs/index.html', 'livenperf'), ('docs/yei/index.html', 'yei')):
    for name in ('description', 'og:description'):
        check(path + ' ' + name, meta(path, name), M[key]['short160'])
if M['livenperf']['long'] not in read(root, 'README.md'):
    bad.append('README.md does not carry the long text of livenperf')
for d, key in zip(sys.argv[1:], ('yei', 'yei_vibe')):
    h = json.loads(read(d, 'fmhub.json'))
    check(d + '/fmhub.json what', h['what'], M[key]['hub300'])
    if 'smk37' in h:
        check(d + '/fmhub.json smk37.what', h['smk37']['what'], M[key]['hub300'])
    if M[key]['short160'] not in ' '.join(read(d, 'README.md').replace('**', '').split()):
        bad.append(d + '/README.md does not carry the short text of ' + key)
print('\n'.join(bad) if bad else 'All published descriptions match.')
sys.exit(1 if bad else 0)
