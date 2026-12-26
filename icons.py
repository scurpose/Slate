from pathlib import Path
import urllib.request as u, concurrent.futures as f,io
from PIL import Image
folder=Path('icons')
folder.mkdir(exist_ok=True)
def get(d):
 p=folder/(d+'.png')
 if p.exists():return
 try:
  b=u.urlopen('https://www.google.com/s2/favicons?domain='+d+'&sz=64',timeout=10).read()
  im=Image.open(io.BytesIO(b))
  if im.format=='PNG':p.write_bytes(b)
 except:print(d)
list(f.ThreadPoolExecutor(10).map(get,set(x.split('|')[3] for x in Path('catalog.txt').read_text(encoding='utf-8-sig').splitlines() if x.count('|')>=3)))
