import json, re, collections, sys
g=json.load(open('graph.json'))
order=g['order']; idx={n:i for i,n in enumerate(order)}
base=lambda s: re.sub(r' \(DR\)$','',s)
def nid(n): return 'n_'+re.sub(r'[^A-Za-z0-9]','_',n)
CL=[ # cluster id, title EN, title ES, members, chain label
 ('c_show','SHOW mode','Modo SHOW',['SHOW STAGE','SHOW SETLIST','SHOW STAGE LAYER'],None),
 ('c_stage','STAGE screen (REH)','Pantalla ESCENARIO (REH)',['STAGE'],None),
 ('c_trk','Instruments','Instrumentos',['TRACKS'],None),
 ('c_l1','Level 1 · Setlist','Nivel 1 · Setlist',['SETLIST','SONGS','PRESETS','USER','TOOLS'],'SELECT +'),
 ('c_l2','Level 2 · Song','Nivel 2 · Canción',['SONG','NAME'],'SELECT +'),
 ('c_l3','Level 3 · Parts','Nivel 3 · Partes',['PARTS','PARTS 2','PARTS 3','PART LINK','PART NAME'],'SELECT +'),
 ('c_l4','Level 4 · Sounds','Nivel 4 · Sonidos',['SOUNDS'],None),
 ('c_l5','Level 5 · Grooves','Nivel 5 · Grooves',['GROOVES'],None),
 ('c_drum','Drums (drum track)','Batería (pista DR)',['DRUMS GRID','DRUMS KIT','DRUMS SOUND'],None),
 ('c_edit','EDIT · the sound','EDIT · el sonido',['EDIT 1','EDIT 2','EDIT FILTER','VOICE','VOICE 2'],'EDIT / SELECT +'),
 ('c_env','ENV','ENV',['ENV','ENV DEST'],'ENV / SELECT +'),
 ('c_lfo','LFO','LFO',['LFO','LFO 2','LFO DEST'],'LFO / SELECT +'),
 ('c_fx','FX','FX',['FX','FILTER','SLICER','INSERT','INSERT 2','DLY','REV/CHO'],'FX / SELECT +'),
 ('c_sel','SEL (key, scale)','SEL (tonalidad, escala)',['SEL','SEL 2'],'SEL / SELECT +'),
 ('c_arp','ARP','ARP',['ARP','ARP 2','ARP PAT'],'ARP / SELECT +'),
 ('c_glo','GLO · the whole unit','GLO · todo el equipo',['GLOBAL','MASTER','SYSTEM','DRUMS','MIDI','MIDI 2','MIDI 3','MIDI 4','MIDI 5','TEXTURE','TEXTURE 2'],'GLO / SELECT +'),
 ('c_menu','Menu','Menú',['MENU'],None),
]
FAM={c[0]:c for c in CL}
member={m:c[0] for c in CL for m in c[3]}
famclusters={'c_edit':'EDIT','c_env':'ENV','c_lfo':'LFO','c_fx':'FX','c_sel':'SEL','c_arp':'ARP','c_glo':'GLO'}
edges=collections.OrderedDict()
def add(a,b,lab):
    k=(a,b)
    if k in edges:
        if lab not in edges[k]: edges[k].append(lab)
    else: edges[k]=[lab]
# chains in clusters
for c in CL:
    if c[4] and c[0] not in famclusters:
        for x,y in zip(c[3],c[3][1:]): add(nid(x),nid(y),c[4])
core={'STAGE','TRACKS','SETLIST','SONGS','PRESETS','USER','TOOLS','SONG','NAME','PARTS','PARTS 2','PARTS 3','PART LINK','PART NAME','SOUNDS','GROOVES','DRUMS GRID','DRUMS KIT','DRUMS SOUND','SHOW STAGE','SHOW SETLIST','SHOW STAGE LAYER'}
fam_first={'EDIT':'EDIT 1','ENV':'ENV','LFO':'LFO','FX':'FX','SEL':'SEL','ARP':'ARP','GLO':'GLOBAL'}
for x,a,y in g['edges']:
    xb,yb=base(x),base(y)
    if xb not in core or xb==yb: continue
    if a.startswith('ALGO') or a=='OCT+' or a=='HOME hold': continue
    if a=='HOME hold 3 s' and not xb.startswith('SHOW') and xb!='STAGE': continue
    if a=='SELECT +' and member.get(xb)==member.get(yb) and FAM[member[xb]][4]: continue
    if a in fam_first and yb==fam_first[a] and not xb.startswith('SHOW') and xb!='STAGE': continue   # (the hub has them)
    if a=='SEQ' and yb=='GROOVES' and xb not in ('STAGE','DRUMS GRID','DRUMS KIT','DRUMS SOUND'): continue
    if a=='HOME' and xb in ('GROOVES','DRUMS KIT','DRUMS SOUND'): continue    # (back: where it was opened)
    if a=='EDIT' and yb=='EDIT 1' and xb!='TRACKS': continue
    lab=a
    if x=='TRACKS (DR)' and a in ('SAVE','EDIT'): lab=a+' (DR)'
    if x=='TRACKS' and a in ('SAVE','EDIT'): lab=a+' (T1–T3)'
    if yb not in member: continue
    if member[yb] in famclusters:
        add(nid(xb),'famg' if member[yb]=='c_glo' else 'fam',lab); continue
    add(nid(xb),nid(yb),lab)
# hub and back
for b,f in fam_first.items(): add('hub','fam' if b!='GLO' else 'famg',b)
add('hub',nid('GROOVES'),'SEQ'); add('hub',nid('MENU'),'HOME hold'); add('hub',nid('SHOW STAGE'),'HOME hold 3 s')
add('fam','back','HOME'); add('famg','back','HOME')
add(nid('GROOVES'),'back','HOME'); add(nid('DRUMS KIT'),'back','HOME'); add(nid('DRUMS SOUND'),'back','HOME'); add(nid('MENU'),'back','HOME hold')
# one edge from a cluster when every page of it does the same
inv={nid(m):c[0] for c in CL for m in c[3]}
groups=collections.defaultdict(list)
for (x,y),labs in list(edges.items()):
    for l in labs: groups[(inv.get(x),y,l)].append(x)
for (c,y,l),xs in groups.items():
    if c and len(FAM[c][3])>1 and len(set(xs))==len(FAM[c][3]) and inv.get(y)!=c:
        for x in xs:
            edges[(x,y)].remove(l)
            if not edges[(x,y)]: del edges[(x,y)]
        add(c,y,l)
W,H=180,206
def node(n):
    return {'id':nid(n),'width':W,'height':H,'labels':[{'text':n}]}
kids=[]
for c in CL:
    if c[0] in famclusters: continue
    kids.append({'id':c[0],'labels':[{'text':c[1]}],'children':[node(m) for m in c[3]],
                 'layoutOptions':{'elk.algorithm':'layered','elk.direction':'RIGHT','elk.padding':'[top=34,left=14,bottom=14,right=14]','elk.spacing.nodeNode':'28'}})
kids.append({'id':'fam','width':300,'height':70,'labels':[{'text':'fam'}]})
kids.append({'id':'famg','width':300,'height':70,'labels':[{'text':'famg'}]})
kids.append({'id':'hub','width':300,'height':70,'labels':[{'text':'hub'}]})
kids.append({'id':'back','width':300,'height':70,'labels':[{'text':'back'}]})
E=[{'id':f'e{i}','sources':[a],'targets':[b],'labels':[{'text':' / '.join(l),'width':8+7.2*len(' / '.join(l)),'height':18}]} for i,((a,b),l) in enumerate(edges.items())]
G={'id':'root','layoutOptions':{'elk.algorithm':'layered','elk.direction':'RIGHT','elk.hierarchyHandling':'INCLUDE_CHILDREN',
   'elk.layered.spacing.nodeNodeBetweenLayers':'90','elk.spacing.nodeNode':'60','elk.spacing.edgeLabel':'4','elk.edgeLabels.inline':'false',
   'elk.layered.edgeLabels.sideSelection':'ALWAYS_UP','elk.edgeRouting':'ORTHOGONAL','elk.spacing.edgeEdge':'14','elk.layered.spacing.edgeEdgeBetweenLayers':'14',
   'elk.layered.nodePlacement.strategy':'BRANDES_KOEPF'},'children':kids,'edges':E}
json.dump(G,open('elk_in.json','w'))
json.dump({'clusters':[[c[0],c[1],c[2],c[3]] for c in CL],'img':{n:idx[n] for c in CL for n in c[3]}},open('meta.json','w'))
print(len(E),'edges')

