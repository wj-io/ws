'use strict';
const test = require('node:test');
const assert = require('node:assert/strict');
const { analyze, lex, packageInfo } = require('../extensions/ws-language/symbols');

test('source lexer preserves UTF-16 positions and skips comment/string pseudo declarations', () => {
    const text = '-- function fake() end\nlocal text="function nope() end"\n--[=[ local hidden = 1 ]=]\nlocal emoji="😀"; local function real(a:integer):integer return a end\nreal(2)';
    const model = analyze(text, 'source.ws');
    assert.deepEqual(model.symbols.filter(s => s.kind === 'function').map(s => s.name), ['real']);
    const position = text.lastIndexOf('real');
    assert.equal(model.resolve(position).start, text.indexOf('real'));
    assert.equal(model.resolve(text.indexOf('fake')), undefined);
    assert.equal(model.resolve(text.indexOf('nope')), undefined);
    assert.equal(lex(text).find(t => t.value === 'real').start, text.indexOf('real'));
});

test('local functions, typed parameters and returned aliases resolve to their actual definitions', () => {
    const text = 'local function add(a: integer, b: integer): integer\n return a+b\nend\nlocal count=add(2,3)\nreturn {sum=add}';
    const model = analyze(text, 'calc.ws');
    const fn = model.symbols.find(s => s.name === 'add');
    assert.equal(fn.signature, 'add(a: integer, b: integer): integer');
    assert.equal(model.resolve(text.indexOf('a+b')).kind, 'parameter');
    assert.equal(model.resolve(text.indexOf('a+b')).start, text.indexOf('a:'));
    assert.equal(model.exports.sum, fn);
    assert.equal(model.resolve(text.indexOf('add(2')).id, fn.id);
    assert.equal(model.callAt(text.indexOf('3)')).activeParameter, 1);
    assert.equal(model.callAt(text.indexOf('3)')).target, fn);
});

test('shadowed locals and function parameters keep separate reference identities', () => {
    const text = 'local name=1\ndo\n local name=2\n print(name)\nend\nlocal function f(name:integer)\n print(name)\nend\nprint(name)';
    const model = analyze(text, 'scopes.ws');
    const [outer, inner, parameter] = model.symbols.filter(s => s.name === 'name');
    assert.equal(model.resolve(text.indexOf('print(name)') + 6), inner);
    assert.equal(model.resolve(text.lastIndexOf('print(name)') + 6), outer);
    assert.equal(model.resolve(text.indexOf('print(name)', text.indexOf('local function')) + 6), parameter);
    assert.equal(model.references(outer.start).length, 2);
    assert.equal(model.references(inner.start).length, 2);
    assert.equal(model.references(parameter.start).length, 2);
});

test('local declarations see the prior binding in their initializer; local function is recursive', () => {
    const text = 'local value=1\ndo\n local value=value\n print(value)\nend\nlocal function again(n:integer):integer return again(n-1) end';
    const model = analyze(text);
    const values = model.symbols.filter(s => s.name === 'value');
    assert.equal(model.resolve(text.indexOf('=value') + 1), values[0]);
    assert.equal(model.resolve(text.indexOf('print(value)') + 6), values[1]);
    const recursive = model.symbols.find(s => s.name === 'again');
    assert.equal(model.resolve(text.lastIndexOf('again')), recursive);
});

test('module table functions and inline return-table functions expose their actual names and bodies', () => {
    const text = 'local M={}\nfunction M.hello(name:string):string return name end\nM.init=function() return 42 end\nM.hello("world")\nreturn M';
    const model = analyze(text, 'module.ws');
    assert.deepEqual(Object.keys(model.exports), ['hello', 'init']);
    assert.equal(model.resolve(text.lastIndexOf('hello')).name, 'hello');
    assert.equal(model.exports.hello.signature, 'hello(name:string):string');
    assert.equal(model.exports.init.kind, 'function');
    assert.equal(model.exports.init.signature, 'init()');
    const inline = analyze('return {run=function(value:integer):integer return value end}', 'inline.ws');
    assert.equal(inline.exports.run.kind, 'function');
    assert.equal(inline.exports.run.parameters[0].name, 'value');
});

test('forward local function assignment preserves the original local identity', () => {
    const text = 'local run\nrun=function(value:integer):integer return value end\nrun(7)\nreturn {run=run}';
    const model = analyze(text, 'forward.ws');
    const original = model.symbols.find(s => s.name === 'run');
    assert.equal(model.resolve(text.indexOf('run(7)')), original);
    assert.equal(model.exports.run, original);
    assert.equal(original.kind, 'function');
    assert.equal(original.implementationStart, text.indexOf('run='));
});

test('record/interface members and nested SDK records resolve from explicit types', () => {
    const text = 'local record Reader\n read: function(Reader, integer):string\n value:integer\nend\nlocal reader:Reader\nreader:read(2)\nreader.value';
    const model = analyze(text, 'reader.ws');
    assert.equal(model.resolve(text.lastIndexOf('read(2)')).kind, 'function');
    assert.equal(model.resolve(text.lastIndexOf('value')).start, text.indexOf('value:'));
    assert.equal(model.callAt(text.indexOf('2)')).method, true);
    assert.deepEqual(model.completions(text.indexOf('reader.value') + 7).map(s => s.name), ['read', 'value']);
    const nested = analyze('local record Types\n record Reader\n read:function(Reader,integer):string\n end\nend\nreturn Types');
    assert.equal(nested.exports.Reader.members.read.kind, 'function');
    assert.equal(nested.exports.Reader.members.read.parameters[1].type, 'integer');
});

test('require strings, imported members, type imports and reassignment are conservative', () => {
    const text = 'local api=require("app.api")\napi.run(1)\nlocal type T=require("ws.types")\nlocal reader:T.WsTcpStream\nreader:read(2)\napi={}\napi.run(3)';
    const model = analyze(text, 'imports.ws');
    assert.equal(model.resolve(text.indexOf('app.api')).imported, 'app.api');
    assert.equal(model.resolve(text.indexOf('run(1)')).member, 'run');
    assert.equal(model.resolve(text.indexOf('read(2)')).member, 'WsTcpStream.read');
    assert.equal(model.resolve(text.indexOf('read(2)')).imported, 'ws.types');
    assert.equal(model.resolve(text.indexOf('run(3)')), undefined);
    const pending = model.completions(text.indexOf('api.run(1)') + 4)[0];
    assert.equal(pending.imported, 'app.api');
    assert.equal(pending.completion, true);
    assert.equal(pending.prefix, '');
});

test('branch and loop locals have correct visibility and repeat conditions retain their locals', () => {
    const text = 'local n=0\nif true then local inner=1; print(inner) else print(inner) end\nfor n=1,3 do print(n) end\nprint(n)\nrepeat local ready=true until ready\nprint(ready)';
    const model = analyze(text, 'blocks.ws');
    assert.equal(model.resolve(text.indexOf('print(inner)') + 6).name, 'inner');
    assert.equal(model.resolve(text.lastIndexOf('print(inner)') + 6), undefined);
    const ns = model.symbols.filter(s => s.name === 'n');
    assert.equal(model.resolve(text.indexOf('print(n)') + 6), ns[1]);
    assert.equal(model.resolve(text.lastIndexOf('print(n)') + 6), ns[0]);
    assert.equal(model.resolve(text.indexOf('until ready') + 6).name, 'ready');
    assert.equal(model.resolve(text.lastIndexOf('print(ready)') + 6), undefined);
});

test('function docs supplement signatures without replacing explicit WS types', () => {
    const text = '--- Adds an amount.\n---@param amount string label only\n---@return integer result\nlocal function add(amount:integer)\n return amount\nend\nreturn {add=add}';
    const model = analyze(text);
    assert.equal(model.exports.add.doc.summary, 'Adds an amount.');
    assert.equal(model.exports.add.parameters[0].type, 'integer');
    assert.equal(model.exports.add.parameters[0].description, 'label only');
    assert.equal(model.exports.add.returns[0].type, 'integer');
});

test('package metadata accepts only the compiler literal subset without evaluating code', () => {
    assert.deepEqual(packageInfo('return {module="app"}'), { owner: 'app', module: 'app', public: false });
    assert.deepEqual(packageInfo('-- public\nreturn {public=true};'), { owner: undefined, module: undefined, public: true });
    for (const text of ['return {public=false}', 'return {module="app",public=true}', 'return {module="app",module="other"}', 'return {public=true,x=run()}', 'return {module="../other"}', 'return {module="a\\nb"}', 'return {module="app"}; run()', '--[[ hidden ]]\nreturn {public=true}', 'return {module=[[app]]}']) assert.equal(packageInfo(text), undefined, text);
});

test('cyclic aliases and recursive documentation types do not recurse in completion', () => {
    const alias = 'local a\nlocal b=a\na=b\na.';
    assert.deepEqual(analyze(alias).completions(alias.length), []);
    const recursive = 'local type A=B\nlocal type B=A\nlocal value:A\nvalue.';
    assert.deepEqual(analyze(recursive).completions(recursive.length), []);
});

test('EmmyLua classes, fields, aliases and parameter types navigate without changing WS annotations', () => {
    const text = '---@class Reader\n---@field read fun(self:Reader, count:integer):string Read bytes\n\n---@alias Input Reader\n\n---@param input Input source\nlocal function consume(input)\n return input:read(4)\nend\nreturn {consume=consume}';
    const model = analyze(text);
    const member = model.resolve(text.lastIndexOf('read(4)'));
    assert.equal(member.name, 'read');
    assert.equal(member.parameters[0].name, 'self');
    assert.equal(member.parameters[1].type, 'integer');
    assert.equal(model.resolve(text.indexOf('Input source')).name, 'Input');
    assert.equal(model.resolve(text.indexOf('input Input')).kind, 'parameter');
});

test('reassigned table variables do not retain obsolete dynamic members', () => {
    const text = 'local M={}\nfunction M.old() end\nM.old()\nM={}\nM.old()';
    const model = analyze(text);
    assert.equal(model.resolve(text.indexOf('old()\nM=' )).name, 'old');
    assert.equal(model.resolve(text.lastIndexOf('old()')), undefined);
});

test('call results and binary operands are not mistaken for function or module aliases', () => {
    for (const expression of ['f()', 'f\n()', 'f + 1', 'f\n+ 1', 'f and f', '(f)', 'require("api")()']) {
        const text = 'local function f():integer return 1 end\nlocal x=' + expression + '\nx()\nreturn {x=x}';
        const model = analyze(text);
        assert.equal(model.symbols.find(s => s.name === 'x').kind, 'variable', expression);
        assert.equal(model.exports.x.kind, 'variable', expression);
    }
    const alias = analyze('local function f():integer return 1 end\nlocal x=f\nx()');
    assert.equal(alias.symbols.find(s => s.name === 'x').kind, 'function');
});

test('conditional, loop and other-function writes do not replace unconditional member definitions', () => {
    for (const block of ['if condition then\nM.run=function():integer return 2 end\nend',
        'for i=1,2 do\nM.run=function():integer return 2 end\nend',
        'local function change()\nM.run=function():integer return 2 end\nend']) {
        const text = 'local M={run=function():integer return 1 end}\nlocal condition:boolean=false\n' + block + '\nM.run()\nreturn M';
        const model = analyze(text);
        assert.equal(model.resolve(text.lastIndexOf('run()')), undefined, block);
        assert.equal(model.exports.run, undefined, block);
    }
    const text = 'local M={run=function():integer return 1 end}\nM.run()\nM.run=function():integer return 2 end\nM.run()\nreturn M';
    const model = analyze(text);
    assert.equal(model.resolve(text.indexOf('M.run()') + 2).start, text.indexOf('run='));
    assert.equal(model.resolve(text.lastIndexOf('M.run()') + 2).start, text.indexOf('M.run=function') + 2);
    assert.equal(model.exports.run.start, text.indexOf('M.run=function') + 2);
    const nested = analyze('local M={nested={run=function() end}}\nif condition then M.nested.run=function() end end\nreturn M');
    assert.equal(nested.exports.nested.members.run, undefined);
});

test('uncertain variable writes do not claim a later function or imported module implementation', () => {
    const text = 'local api=require("first")\nif condition then api=require("second") end\napi.run()\nlocal forward\nif condition then forward=function() return 1 end end\nforward()';
    const model = analyze(text);
    assert.equal(model.resolve(text.lastIndexOf('run()')), undefined);
    const forward = model.symbols.find(s => s.name === 'forward');
    assert.equal(forward.kind, 'variable');
    assert.equal(forward.implementationStart, undefined);
});

test('explicit WS record fields take priority over initializer table keys', () => {
    const text = 'local record User name:string end\nlocal u:User={name="a"}\nprint(u.name)';
    const model = analyze(text);
    const value = model.resolve(text.lastIndexOf('name'));
    assert.equal(value.start, text.indexOf('name:string'));
    assert.equal(value.type, 'string');
});

test('WS global function and type prefixes bind the file scope from nested functions', () => {
    const text = 'local function outer()\n global function exposed(value:integer):integer return value end\n global record Result value:integer end\n global type Count=integer\nend\nexposed(1)\nlocal result:Result\nresult.value';
    const model = analyze(text);
    assert.equal(model.resolve(text.lastIndexOf('exposed')).scope.kind, 'file');
    assert.equal(model.resolve(text.lastIndexOf('value')).owner.name, 'Result');
    assert.equal(model.symbols.find(s => s.name === 'Count').scope.kind, 'file');
});
