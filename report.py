from pathlib import Path
import json,collections
rows=[s.split('|') for s in Path('catalog.txt').read_text(encoding='utf-8-sig').splitlines() if '|' in s]
result={e[0]:e for e in map(json.loads,Path('build/packages.jsonl').read_text(encoding='utf8').splitlines())}
packages=[r for r in rows if ':' not in r[1] or r[1].startswith('store:')]
assert len(rows)==len(set(r[1] for r in rows))==321
assert len(packages)==285
assert all(result[r[1]][1]==0 for r in packages)
assert all(not any('No applicable installer' in x for x in result[r[1]][3]) for r in packages)
from datetime import date
report = [f'WinGet package metadata checked on {date.today().isoformat()} for Windows x64. No installations were performed.',
          'Application | Package ID | Version reported by the source']
for name,id,*_ in packages:
 data=result[id][2]
 report.append(name.lstrip('*')+' | '+id+' | '+next((s.split(': ',1)[1] for s in data if s.startswith('Version: ')),'-'))
Path('packages-report.txt').write_text('\n'.join(report),encoding='utf-8-sig')
print(len(rows),len(packages),sum(r[0].startswith('*') for r in rows),collections.Counter(r[1].split(':')[0] for r in rows if ':' in r[1]))
