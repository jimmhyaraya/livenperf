import json, re, sys, html, os
from PIL import Image
lang=sys.argv[1]; out=sys.argv[2]; imgrel=sys.argv[3]
L=json.load(open('elk_out.json')); M=json.load(open('meta.json'))
T={'en':{'hub':['Any screen in REH','(except STAGE)'],'back':['Menu closed: back','to the screen it was on'],'fam':['Sound pages','EDIT ENV LFO FX SEL ARP (panel 2)'],'famg':['GLO pages','the whole unit (panel 2)']},
   'es':{'hub':['Cualquier pantalla en REH','(salvo ESCENARIO)'],'back':['Menú cerrado: vuelve','a la pantalla donde estaba'],'fam':['Páginas del sonido','EDIT ENV LFO FX SEL ARP (panel 2)'],'famg':['Páginas GLO','todo el equipo (panel 2)']}}[lang]
ctitle={c[0]:(c[1] if lang=='en' else c[2]) for c in M['clusters']}
names={}
for c in M['clusters']:
    for m in c[3]: names['n_'+re.sub(r'[^A-Za-z0-9]','_',m)]=m
os.makedirs('pub/img',exist_ok=True)
for m,i in M['img'].items():
    f='pub/img/'+re.sub(r'[^A-Za-z0-9]','_',m).lower()+'.png'
    Image.open(f'img/{i:03d}.ppm').convert('RGB').save(f,optimize=True)
S=[]
W,H=L['width'],L['height']
S.append(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W:.0f} {H:.0f}" width="{W:.0f}" height="{H:.0f}" class="navmap" role="img">')
S.append('<defs><marker id="ah" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="7" markerHeight="7" orient="auto-start-reverse"><path d="M0,0 L10,5 L0,10 z" class="ah"/></marker></defs>')
def walk(n,ox,oy):
    for c in n.get('children',[]):
        x,y=ox+c['x'],oy+c['y']
        cid=c['id']
        if cid in ctitle:
            S.append(f'<g class="cl"><rect x="{x:.1f}" y="{y:.1f}" width="{c["width"]:.1f}" height="{c["height"]:.1f}" rx="14"/><text x="{x+14:.1f}" y="{y+23:.1f}">{html.escape(ctitle[cid])}</text></g>')
            walk(c,x,y)
        elif cid in ('hub','back','fam','famg'):
            t=T[cid]
            S.append(f'<g class="note {cid}"><rect x="{x:.1f}" y="{y:.1f}" width="{c["width"]:.1f}" height="{c["height"]:.1f}" rx="35"/><text x="{x+c["width"]/2:.1f}" y="{y+31:.1f}">{html.escape(t[0])}</text><text x="{x+c["width"]/2:.1f}" y="{y+52:.1f}" class="sm">{html.escape(t[1])}</text></g>')
        else:
            m=names[cid]; f=imgrel+re.sub(r'[^A-Za-z0-9]','_',m).lower()+'.png'
            S.append(f'<g class="nd" id="{cid}"><rect x="{x:.1f}" y="{y:.1f}" width="{c["width"]:.1f}" height="{c["height"]:.1f}" rx="8"/><text x="{x+c["width"]/2:.1f}" y="{y+17:.1f}">{html.escape("MIX (TRACKS)" if m=="TRACKS" else m)}</text><image href="{f}" x="{x+3:.1f}" y="{y+24:.1f}" width="{c["width"]-6:.1f}" height="{c["width"]-6:.1f}"/></g>')
def offs(n,ox,oy,acc):
    acc[n['id']]=(ox,oy)
    for c in n.get('children',[]): offs(c,ox+c['x'],oy+c['y'],acc)
    return acc
O=offs(L,0,0,{})
walk(L,0,0)
def edges(n):
    for e in n.get('edges',[]):
        cx,cy=O.get(e.get('container',n['id']),(0,0))
        for s in e.get('sections',[]):
            pts=[s['startPoint']]+s.get('bendPoints',[])+[s['endPoint']]
            d='M'+' L'.join(f'{cx+p["x"]:.1f},{cy+p["y"]:.1f}' for p in pts)
            S.append(f'<path class="ed" d="{d}" marker-end="url(#ah)"/>')
        for lb in e.get('labels',[]):
            x,y=cx+lb['x'],cy+lb['y']
            S.append(f'<g class="lb"><rect x="{x-2:.1f}" y="{y-1:.1f}" width="{lb["width"]+4:.1f}" height="{lb["height"]+2:.1f}" rx="4"/><text x="{x+lb["width"]/2:.1f}" y="{y+13.5:.1f}">{html.escape(lb["text"])}</text></g>')
    for c in n.get('children',[]): edges(c)
EL=[]
s0=len(S); edges(L); EL=S[s0:]; del S[s0:]
# edges under labels: paths first, then labels
S+= [x for x in EL if x.startswith('<path')]+[x for x in EL if not x.startswith('<path')]
S.append('</svg>')
open(out,'w').write('\n'.join(S))
