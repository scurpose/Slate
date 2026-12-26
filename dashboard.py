import urllib.request as u,concurrent.futures as f
from pathlib import Path
def get(s):
 d,*names=s.split(':')
 for name in names:
  try:
   b=u.urlopen('https://cdn.jsdelivr.net/gh/homarr-labs/dashboard-icons/png/'+name+'.png',timeout=8).read()
   if b.startswith(b'\x89PNG') and len(b)<250000:
    Path('icons',d+'.png').write_bytes(b)
    print(d,name,len(b));return
  except:pass
 print('missing',d)
list(f.ThreadPoolExecutor(12).map(get,'google.com:google-chrome:chrome microsoftedge.microsoft.com:microsoft-edge:edge opera.com:opera telegram.org:telegram whatsapp.com:whatsapp thunderbird.net:thunderbird github.com:github-light gimp.org:gimp drive.google.com:google-drive code.visualstudio.com:visual-studio-code:vscode obsproject.com:obs-studio blender.org:blender figma.com:figma videolan.org:vlc 7-zip.org:7zip:7-zip'.split()))
