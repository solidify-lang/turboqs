const fs = require('fs');
const path = require('path');
const site = process.env.TURBOQS_SITE || path.join(process.env.HOME, 'solidify-site');
global.window = { SolidifyPlayground: require(path.join(site, 'engine.js')) };
global.window.SolidifyVM = require(path.join(site, 'vm.js'));
global.window.SolidifyTurbo = require(path.join(site, 'turbo.js'));
const Turbo = global.window.SolidifyTurbo;

function host() {
  let out = '';
  return {
    writeStdout: (t) => { out += t; },
    writeStderr: () => {},
    stdoutText: () => out,
    stderrText: () => '',
    read: () => -1,
    writeFd: () => -1,
    open: () => -1,
    close: () => {},
    baseDir: '',
    loadModule: async (p) => { throw new Error('module ' + p + ' is not available in turboQS CLI'); },
    out: () => out
  };
}

async function main() {
  const args = process.argv.slice(2);
  if (args.length < 2) {
    console.error('turboQS — Solidify compiler with quantum intrinsics');
    console.error('usage: node turboqs.js run <file.sld>');
    console.error('       node turboqs.js compile <file.sld> -o <out.js>');
    process.exit(1);
  }
  const cmd = args[0];
  const file = args[1];
  const source = fs.readFileSync(file, 'utf8');
  const h = host();
  const image = await global.window.SolidifyPlayground.prepare(source, h);
  const Compiler = global.window.SolidifyVM.Compiler;
  const compiler = new Compiler(image);
  const compiled = compiler.compile();
  compiled.decls = image.kids;
  const turbo = new Turbo.Turbo(compiled, h);
  if (cmd === 'compile') {
    const outIdx = args.indexOf('-o');
    const out = outIdx >= 0 ? args[outIdx + 1] : 'out.js';
    const bundle = '#!/usr/bin/env node\nconst src = ' + JSON.stringify(turbo.source) + ';\nconst { H, main } = new Function(src)();\nconst code = Number(main());\nprocess.stdout.write(H.out);\nprocess.exit(code);\n';
    fs.writeFileSync(out, bundle);
    console.log('turboQS: ' + file + ' -> ' + out);
  } else if (cmd === 'run') {
    const value = turbo.run();
    process.stdout.write(turbo.compiled.H.out);
    process.stdout.write('\nexit ' + value + '\n');
  }
}
main().catch((e) => { console.error('turboQS: ' + e.message); process.exit(1); });
