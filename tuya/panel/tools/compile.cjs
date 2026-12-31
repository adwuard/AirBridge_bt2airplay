const fs = require('node:fs');
const ts = require('typescript');

module.exports = function compile(fileName) {
  return ts.transpileModule(fs.readFileSync(fileName, 'utf8'), {
    fileName,
    compilerOptions: {
      target: ts.ScriptTarget.ES2019, jsx: ts.JsxEmit.React,
      module: ts.ModuleKind.CommonJS, esModuleInterop: true,
    },
  }).outputText;
};
