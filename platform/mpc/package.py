"""Package validated CFMatrix for MPC. Run after build.py."""
from pathlib import Path
from zipfile import ZipFile,ZIP_DEFLATED
import json,sys
root=Path(__file__).resolve().parents[2]
project=root/'platform/mpc/CFMatrix'
folder=project/'build/Synth Patch Vault - VST - CFMatrix 6000'
manifest=json.loads((folder/'plugin.json').read_text())
version=manifest['version']
for key in ('file32','file64'):
 assert (folder/manifest[key]).read_bytes()[:4]==b'\x7fELF'
assert (folder/'Plugin Skins/TUI.json').read_bytes()==(project/'skins/TUI.json').read_bytes()
assert (folder/'Plugin Skins/browser_images/soundsmode.png').read_bytes()==(project/'browser_images/soundsmode.png').read_bytes()
out=Path(sys.argv[1] if len(sys.argv)>1 else '.').resolve()
archive=out/f'CFMatrix-{version}-MPC.zip'
with ZipFile(archive,'w',ZIP_DEFLATED) as z:
 for p in sorted(folder.rglob('*')):
  if p.is_file() and not {"DATA","Patches"}.intersection( p.relative_to(folder).parts):z.write(p,'VST2 Plugins/'+str(p.relative_to(folder.parent)))
 for d in ["Roms","Matrix-1000","Matrix-6","User","Favorites"]:z.writestr("VST2 Plugins/"+folder.name+"/DATA/"+d+"/",b"")
 z.write(root/'platform/mpc/README.md','CFMatrix-102-Guia.md')
 z.write(root/'AVISO-LEGAL.md','AVISO-LEGAL.md')
 report=out/'CFMatrix-102-Testes.txt'
 if report.exists():z.write(report,report.name)
 for p in ['platform/mpc/LICENSE-ENDLESS','platform/mpc/vault/LICENSE-original','third_party/mpc-plugin-sdk/tools/fonts/OFL-Roboto.txt','third_party/mpc-plugin-sdk/tools/fonts/OFL-TitilliumWeb.txt','app/web/fonts/OFL.txt','LICENSE','LICENSING.md','third_party/mpc-plugin-sdk/LICENSE','platform/mpc/infekt/LICENSE-ADDITIONAL-PERMISSION.md','platform/mpc/infekt/LICENSE-GPL-3.0']:
  z.write(root/p,'Licencas/'+p)
with ZipFile(archive) as z:assert z.testzip() is None
print(archive)
