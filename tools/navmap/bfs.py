import subprocess, shutil, os, json, collections
AN=["HOME","SAVE","SEQ","EDIT","GLO","ENV","LFO","FX","SEL","ARP","SELECT +","HOME hold","HOME hold 3 s","OCT+","ALGORITHM: DR","ALGORITHM: T1"]
os.makedirs('shots',exist_ok=True); os.makedirs('img',exist_ok=True)
nodes={}; order=[]; edges=[]
q=collections.deque([[]])
first=True
while q:
    path=q.popleft()
    out=subprocess.run(['./nav',','.join(map(str,path))],capture_output=True,text=True).stdout.strip().split('\n')
    here=out[0].split('\t')[1]
    if first:
        nodes[here]=path; order.append(here); shutil.copy('shots/here.ppm',f'img/{len(order)-1:03d}.ppm'); first=False
    if nodes.get(here)!=path:   # (reached first by another path)
        continue
    for l in out[1:]:
        a,to=l.split('\t'); a=int(a)
        if to==here: continue
        edges.append((here,AN[a],to))
        if to not in nodes:
            nodes[to]=path+[a]; order.append(to)
            shutil.copy(f'shots/try_{a}.ppm',f'img/{len(order)-1:03d}.ppm')
            q.append(path+[a])
json.dump({'order':order,'paths':nodes,'edges':edges},open('graph.json','w'),indent=1)
print(len(order),len(edges))
