from pathlib import Path
import concurrent.futures, subprocess, json
rows=[r.split('|') for r in Path('catalog.txt').read_text(encoding='utf-8-sig').splitlines() if '|' in r]
def check(r):
 id=r[1]
 if ':' in id and not id.startswith('store:'):return
 src='msstore' if id.startswith('store:') else 'winget'
 try:
  pkg,*arch=id.split(':')[-1].split('@')
  opts=['--architecture',arch[0]] if arch else []
  res=subprocess.run(['winget','show','--exact','--id',pkg,'-s',src,'--disable-interactivity']+opts,capture_output=True,timeout=50)
  s=res.stdout.decode('utf8',errors='ignore').replace('\r','\n')
  lines=[x.strip() for x in s.splitlines() if x.strip() and x.strip() not in ['-','/','|','\\']]
  return [id,res.returncode,lines[:4], [x for x in lines if 'Installer Type:' in x or 'Installer Url:' in x or 'applicable' in x]]
 except Exception as e:return [id,-1,str(e),[]]
Path('build').mkdir(exist_ok=True)
if not Path('build/packages.jsonl').exists():Path('build/packages.jsonl').touch()
checked={j[0] for j in map(json.loads,Path('build/packages.jsonl').read_text(encoding='utf8').splitlines()) if not j[1]}
rows=[r for r in rows if r[1] not in checked]
with open('build/packages.jsonl','a',encoding='utf8') as out:
 for row in concurrent.futures.ThreadPoolExecutor(1).map(check,rows):
  if row:
   out.write(json.dumps(row,ensure_ascii=False)+'\n');out.flush()
   if row[1]:print(row[:2])
