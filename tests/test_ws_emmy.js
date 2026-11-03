'use strict';

const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const { documentationBefore, documentationBlocks, parseDocumentation, typeEnd, ANNOTATION_TAGS } = require('../extensions/ws-language/emmy');

test('adjacent EmmyLua documentation preserves UTF-16 declaration positions and signature prose', () => {
    const text = '---计算 🦊 两个值。\n---@param left number @第一个值。\n---@param callback fun(a: number, b: string): boolean @回调。\n---@return number sum @合计。\nlocal function add(left: number): number\n return left\nend';
    const doc = documentationBefore(text, text.indexOf('local function'));
    assert.equal(doc.summary, '计算 🦊 两个值。');
    assert.equal(doc.params[0].type, 'number');
    assert.equal(doc.params[0].description, '第一个值。');
    assert.equal(text.slice(doc.params[0].start, doc.params[0].end), 'left');
    assert.equal(doc.params[1].type, 'fun(a: number, b: string): boolean');
    assert.equal(doc.params[1].description, '回调。');
    assert.deepEqual(doc.returns, [{ type: 'number', name: 'sum', description: '合计。' }]);
    assert.equal(doc.start, 0);
    assert.equal(text.slice(doc.end, text.indexOf('local function')), '\n');
});

test('strings, long comments, code comments and detached blocks cannot impersonate documentation', () => {
    const fake = [
        'local text = [[\n---Fake\n---@param no string\n]]\nlocal value = 1',
        'local text = [=[\n---Fake\n---@param no string\n]=]\nlocal value = 1',
        '--[=[\n---Fake\n---@param no string\n]=]\nlocal value = 1',
        'local text = "escaped\\\n---Fake\\\n---@param no string"\nlocal value = 1',
        'local other = 1 ---Inline documentation\nlocal value = 1',
        '---Separated\n\nlocal value = 1',
        '---Before ordinary comment\n--not a documentation line\nlocal value = 1',
        '----A separator, not documentation\nlocal value = 1',
    ];
    for (const text of fake) assert.equal(documentationBefore(text, text.lastIndexOf('local value')), undefined, text);
    assert.equal(documentationBefore('---No declaration yet', 3), undefined);
    assert.equal(documentationBefore('', -1), undefined);
});

test('documentation consumes union, generic, table and function types without losing descriptions', () => {
    const doc = parseDocumentation([
        '---Typed utility.',
        '---@param value table<string, (Car | Ship)[]> | nil @Lookup.',
        '---@param callback? fun(input: {name: string, ids: integer[]}): boolean, string @Callback result.',
        '---@param mode "read" | "write" @Operation.',
        '---@return boolean ok, string? err @Failure details.',
        '---@vararg table<string, any> @Additional metadata.',
    ]);
    assert.equal(doc.params[0].type, 'table<string, (Car | Ship)[]> | nil');
    assert.equal(doc.params[0].description, 'Lookup.');
    assert.equal(doc.params[1].optional, true);
    assert.equal(doc.params[1].type, 'fun(input: {name: string, ids: integer[]}): boolean, string');
    assert.equal(doc.params[1].description, 'Callback result.');
    assert.equal(doc.params[2].type, '"read" | "write"');
    assert.deepEqual(doc.returns, [{ type: 'boolean', name: 'ok', description: '' }, { type: 'string?', name: 'err', description: 'Failure details.' }]);
    assert.equal(doc.vararg.name, '...');
    assert.equal(doc.vararg.type, 'table<string, any>');
    assert.equal(typeEnd('fun(a: string, b: table<string, any>): boolean @doc'), 'fun(a: string, b: table<string, any>): boolean'.length);
});

test('classes, aliases, documented fields, generics and metadata retain their EmmyLua spelling', () => {
    const text = '  ---Model documentation.\r\n  ---Additional paragraph.\r\n  ---@class User : BaseUser @A user.\r\n  ---@field private id integer @Stable identity.\r\n  ---@field label? string @Optional label.\r\n  ---@generic T: User, U\r\n  ---@overload fun(value: string): User\r\n  ---@see Factory.create\r\n  ---@deprecated Use UserV2.\r\n  ---@private\r\n  ---@async\r\n  local User = {}';
    const doc = documentationBefore(text, text.indexOf('local User'));
    assert.equal(doc.description, 'Model documentation.\nAdditional paragraph.');
    assert.equal(doc.class.name, 'User');
    assert.equal(doc.class.base, 'BaseUser');
    assert.equal(doc.class.description, 'A user.');
    assert.equal(text.slice(doc.class.start, doc.class.end), 'User');
    assert.equal(doc.fields[0].visibility, 'private');
    assert.equal(text.slice(doc.fields[0].start, doc.fields[0].end), 'id');
    assert.equal(doc.fields[1].optional, true);
    assert.deepEqual(doc.generic, [{ name: 'T', bound: 'User' }, { name: 'U' }]);
    assert.deepEqual(doc.overloads, ['fun(value: string): User']);
    assert.deepEqual(doc.see, ['Factory.create']);
    assert.equal(doc.deprecated, true);
    assert.equal(doc.deprecatedDescription, 'Use UserV2.');
    assert.equal(doc.visibility, 'private');
    assert.equal(doc.async, true);
    const alias = parseDocumentation(['---@alias State', '---| "active" #Running.', '---| "stopped" #Finished.']);
    assert.equal(alias.alias.name, 'State');
    assert.equal(alias.alias.type, '"active" | "stopped"');
    assert.equal(parseDocumentation(['---@type User | nil @Current user.']).type, 'User | nil');
    assert(ANNOTATION_TAGS.some(tag => tag.name === 'param'));
});

test('document edits refresh blocks and malformed tags retain useful text without throwing', () => {
    const original = '---Old summary.\nlocal value = 1';
    const changed = '---New summary.\nlocal value = 1';
    assert.equal(documentationBefore(original, original.indexOf('local')).summary, 'Old summary.');
    assert.equal(documentationBefore(changed, changed.indexOf('local')).summary, 'New summary.');
    assert.equal(documentationBlocks(changed).length, 1);
    const doc = parseDocumentation(['---@param', '---@class', '---@field', '---@unknown retained', '---Explanation.']);
    assert.equal(doc.summary, 'Explanation.');
    assert.equal(doc.params.length, 0);
    assert(doc.tags.some(tag => tag.name === 'unknown' && tag.value === 'retained'));
    assert.doesNotThrow(() => parseDocumentation(['---@param value ' + Array(20000).fill('string').join('|')]));
});

test('comment entry rules and documentation snippets preserve the exact generation directive', () => {
    const directory = path.join(__dirname, '../extensions/ws-language');
    const configuration = JSON.parse(fs.readFileSync(path.join(directory, 'language-configuration.json'), 'utf8'));
    const rule = configuration.onEnterRules.find(value => value.action.appendText === '---');
    const before = new RegExp(rule.beforeText);
    assert(before.test('    ---@param value string'));
    assert(!before.test('    --ws:gen ws run tools/example.gen.ws'));
    assert(!before.test('    --ordinary comment'));
    assert(!before.test('    ----separator'));
    const snippets = JSON.parse(fs.readFileSync(path.join(directory, 'snippets.json'), 'utf8'));
    assert(snippets['Function documentation'].body.some(value => value.startsWith('---@param')));
    assert(snippets['Function documentation'].body.some(value => value.startsWith('---@return')));
    assert(snippets['Generation directive'].body.startsWith('--ws:gen '));
    const grammar = JSON.parse(fs.readFileSync(path.join(directory, 'syntaxes/ws.tmLanguage.json'), 'utf8'));
    assert(grammar.repository.comment.patterns.some(value => value.include === '#documentation-comment'));
    assert(grammar.repository['documentation-comment'].patterns.some(value => value.name === 'storage.type.annotation.ws'));
});
