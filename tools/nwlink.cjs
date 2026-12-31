// Isoler la compatibilite de nwlink 0.0.16 avec Node >= 21.
const fs = require('node:fs');
const {execFileSync} = require('node:child_process');
if (process.argv[2] === 'flags') {
  const flags = execFileSync(process.execPath, [__filename, 'eadk-cflags'], {encoding:'utf8'}).trim();
  const i = flags.indexOf(' -I');
  if (i < 0) throw Error('En-tete EADK introuvable');
  // Chemin relatif stable, meme lorsque le dossier parent contient des espaces.
  fs.writeFileSync(process.argv[3], flags.slice(0,i) + ' -I.tools/node_modules/nwlink/dist/eadk\n');
} else {
  delete globalThis.navigator;
  require('../.tools/node_modules/nwlink/bin/nwlink');
}
