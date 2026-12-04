import json, re, sys, html
lang=sys.argv[1]; out=sys.argv[2]; imgrel=sys.argv[3]
M=json.load(open('meta.json'))
fam=[('c_edit','EDIT'),('c_env','ENV'),('c_lfo','LFO'),('c_fx','FX'),('c_sel','SEL'),('c_arp','ARP'),('c_glo','GLO')]
cl={c[0]:c for c in M['clusters']}
W=180; H=206; GAP=70; X0=170; ROWH=H+70
maxn=max(len(cl[c][3]) for c,_ in fam)
width=X0+maxn*(W+GAP)+40; height=len(fam)*ROWH+20
S=[f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {width} {height}" width="{width}" height="{height}" class="navmap" role="img">',
   '<defs><marker id="ah2" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="7" markerHeight="7" orient="auto-start-reverse"><path d="M0,0 L10,5 L0,10 z" class="ah"/></marker></defs>']
fname=lambda m: imgrel+re.sub(r'[^A-Za-z0-9]','_',m).lower()+'.png'
for r,(c,b) in enumerate(fam):
    y=10+r*ROWH; mem=cl[c][3]; t=cl[c][1] if lang=='en' else cl[c][2]
    S.append(f'<g class="cl"><rect x="6" y="{y}" width="{width-12}" height="{ROWH-14}" rx="14"/><text x="20" y="{y+26}">{html.escape(t)}</text></g>')
    S.append(f'<g class="lb"><rect x="20" y="{y+H/2+20}" width="{8+7.2*len(b)+16}" height="22" rx="4"/><text x="{20+(8+7.2*len(b)+16)/2}" y="{y+H/2+35}">{b}</text></g>')
    S.append(f'<path class="ed" d="M{20+8+7.2*len(b)+16+2},{y+H/2+31} L{X0-4},{y+H/2+31}" marker-end="url(#ah2)"/>')
    for i,m in enumerate(mem):
        x=X0+i*(W+GAP)
        S.append(f'<g class="nd"><rect x="{x}" y="{y+36}" width="{W}" height="{H}" rx="8"/><text x="{x+W/2}" y="{y+53}">{html.escape(m)}</text><image href="{fname(m)}" x="{x+3}" y="{y+60}" width="{W-6}" height="{W-6}"/></g>')
        if i+1<len(mem):
            lab=f'{b} / SELECT +'; lw=8+7.2*len(lab)
            S.append(f'<path class="ed" d="M{x+W},{y+36+H/2} L{x+W+GAP-2},{y+36+H/2}" marker-end="url(#ah2)"/>')
    # one label for the row
    note={'en':f'Each arrow: {b} again or SELECT +.  SELECT − goes back.  HOME: back to the screen it was opened from.','es':f'Cada flecha: {b} otra vez o SELECT +.  SELECT − retrocede.  HOME: vuelve a la pantalla desde donde se abrió.'}[lang]
    if b=='EDIT': note+={'en':'  On the drums (DR): DRUMS KIT and SOUND, panel 1.  EDIT FILTER: ANALOG only.','es':'  En la batería (DR): DRUMS KIT y SOUND, panel 1.  EDIT FILTER: solo ANALOG.'}[lang]
    S.append(f'<text class="rownote" x="{max(X0, 40+9.6*len(t))}" y="{y+26}">{html.escape(note)}</text>')
S.append('</svg>')
open(out,'w').write('\n'.join(S))
