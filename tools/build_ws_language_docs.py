#!/usr/bin/env python3
"""Build the offline ws language reference from checked language/API/SDK data."""
import argparse
from collections import OrderedDict
import hashlib
import html
from html.parser import HTMLParser
import json
from pathlib import Path
import re
from ws_version import read_version

ROOT=Path(__file__).resolve().parents[1]
DOCS=ROOT/'docs/language'
LABELS={'implemented':'已实现','limited':'有限支持','planned':'后续设计'}
SCOPES={'business':'业务 API','test-only':'仅测试','internal-test':'内部测试接口','declarations':'仅类型声明','library':'静态类库'}

def esc(value): return html.escape(str(value),quote=True)
def inline(value): return re.sub(r'`([^`]+)`',r'<code>\1</code>',esc(value))
def table(title,rows,columns):
    if not rows:return ''
    heading=''.join('<th>'+esc(label)+'</th>' for _,label in columns)
    body=''.join('<tr>'+''.join('<td>'+inline(str(row.get(key,'—')) if not isinstance(row.get(key),bool) else ('是' if row[key] else '否'))+'</td>' for key,_ in columns)+'</tr>' for row in rows)
    return f'<section><h4>{esc(title)}</h4><div class="table-scroll"><table><thead><tr>{heading}</tr></thead><tbody>{body}</tbody></table></div></section>'
def examples(rows,runtime=False):
    rendered=[]
    for example in rows:
        language=example.get('language','ws');title=example.get('title','示例')
        expectation=example.get('expect')
        if expectation:title+=' · '+('检查通过' if expectation=='pass' else '预期编译错误')
        if runtime:title+=' · Lua兼容片段（未独立严格WS类型检查）'
        rendered.append(f'<figure class="example"><figcaption><span>{esc(title)}</span><button class="copy-code" type="button">复制</button></figcaption><pre><code data-language="{esc(language)}">{esc(example["code"])}</code></pre></figure>')
    return ''.join(rendered)
def slug(value):return re.sub('[^a-z0-9]+','-',value.lower()).strip('-')
def card(entry):
    status=entry.get('status','implemented')
    scope=entry.get('scope');scope_badge=f'<span class="scope scope-{esc(scope)}">{SCOPES[scope]}</span>' if scope in SCOPES else ''
    result=f'<article class="api-card" id="{esc(entry["id"])}" data-status="{esc(status)}"><div class="api-heading"><h3>{esc(entry["title"])}</h3><div class="entry-badges">{scope_badge}<span class="status status-{status}">{LABELS[status]}</span></div></div><p class="summary">{inline(entry["summary"])}</p>'
    if entry.get('signature'):result+='<pre class="signature">'+esc(entry['signature'])+'</pre>'
    result+=''.join('<p>'+inline(p)+'</p>' for p in entry.get('description',[]))
    result+=table('参数与字段',entry.get('params',[]),[('name','名称'),('type','类型'),('required','必填'),('default','默认'),('description','说明')])
    result+=table('返回值',entry.get('returns',[]),[('name','返回'),('type','类型'),('description','说明')])
    result+=table('错误与失败',entry.get('errors',[]),[('code','错误'),('description','说明')])
    result+=examples(entry.get('examples',[]),entry.get('runtime_examples',False))
    if entry.get('notes'):result+='<aside class="notes"><h4>边界与约定</h4><ul>'+''.join('<li>'+inline(p)+'</li>' for p in entry['notes'])+'</ul></aside>'
    if entry.get('sources'):result+='<div class="source">来源 / 相关文档： '+ ' · '.join(f'<a href="{esc(url)}">{esc(label)}</a>' for label,url in entry['sources'])+'</div>'
    return result+'</article>'

def load():
    data=json.loads((DOCS/'data/language.json').read_text());sdk=json.loads((ROOT/'language/sdk/index.json').read_text())
    data['version']=read_version(ROOT)
    if sdk.get('ws_version') != data['version']:raise ValueError('SDK WS version is stale; run make language-sdk')
    sections=OrderedDict();seen=set()
    def add(section,entry):
        if entry['id'] in seen:raise ValueError('duplicate language anchor: '+entry['id'])
        if entry.get('status','implemented') not in LABELS:raise ValueError('invalid status')
        for key in ['title','summary']:
            if not entry.get(key):raise ValueError('missing '+key+': '+entry['id'])
        seen.add(entry['id']);sections.setdefault(section,[]).append(entry)
    for item in data['entries']:
        entry=dict(item);entry['sources']=[('上游说明 '+str(i+1),url) for i,url in enumerate(item.get('sources',[]))];add(item['section'],entry)
    for filename, section in [('runtime','运行与启动'),('language_compiler','编译与产物'),('script','脚本与生成工具'),('generation','脚本与生成工具'),('native_modules','原生扩展与声明'),('admin','进程管理与终端'),('telnet_debug','进程管理与终端'),('lualib','静态类库与SDK发布')]:
        cli=json.loads((ROOT/f'docs/api/data/{filename}.json').read_text())
        for original in cli['entries']:
            if original.get('status')=='internal' or (filename not in {'language_compiler','lualib','admin','telnet_debug'} and original['category']!='命令行' and original['id']!='ws-release-version'):continue
            entry=dict(original,id='language-'+original['id'],title=original['name'],sources=[('运行时API参考','../api/index.html#'+original['id'])])
            add('编辑器与调试' if original['category']=='编辑器' else section,entry)
    api={entry['id']:entry for p in (ROOT/'docs/api/data').glob('*.json') for entry in json.loads(p.read_text())['entries']}
    expected=set()
    for item in sdk['apis']:
        key='sdk-'+slug(item['name']);expected.add(item['name'])
        if item.get('origin')=='lualib':
            key='sdk-lualib-'+slug(item['name'])+'-'+hashlib.sha256(item['name'].encode()).hexdigest()[:12]
            entry=dict(id=key,title=item['name'],signature=item['declaration'],status='implemented',scope='library',
                summary=item.get('summary') or '扩展类库声明成员。',
                description=item.get('description') or ['从扩展.wd提取的声明；运行时实现由对应library.json提供。'],
                notes=['声明索引仅静态提取可识别的成员，不是完整LSP推导；参数语义和资源约定由扩展维护者文档说明。',
                       '允许环境：'+', '.join(item.get('profiles',[]))+'；类型声明不证明C/Lua实现符合契约。'],
                sources=[('WS声明源码','../../language/sdk/'+item['path']),('类库接入约定','../api/index.html#lualib-manifest')])
            add('SDK · '+item['module'],entry)
            continue
        source=api[item['entry']]
        entry=dict(source,id=key,title=item['name'],signature=item['name']+' : '+item['declaration'],status='implemented',scope=item['scope'],runtime_examples=True,
          notes=[*source.get('notes',[]),'此处展示实际WS声明；动态参数与返回值可能保守为any。以下Lua运行时示例用于说明效果，完整可检查的WS写法见语言章节。',
                 '编译器类型检查不替代原生权限、只读、序列化、版本或容量检查。'],
          sources=[('完整运行时功能说明','../api/index.html#'+source['id']),('WS声明源码','../../language/sdk/'+item['path'])])
        add('SDK · '+item['module'],entry)
    if len(expected)!=sdk['api_count']:raise ValueError('SDK language API coverage mismatch')
    declarations=[]
    library_paths={item['path'] for item in sdk['modules'] if item.get('origin')=='lualib'}
    for path in sorted((ROOT/'language/sdk').rglob('*.wd')):
        name=str(path.relative_to(ROOT/'language/sdk'))
        identity=('decl-lualib-'+slug(name)+'-'+hashlib.sha256(name.encode()).hexdigest()[:12]) if name in library_paths else 'decl-'+slug(name)
        declarations.append({'id':identity,'title':name,'summary':'编译器和编辑器使用的实际声明，来自框架API数据或登记的扩展类库。','status':'implemented',
            'description':['声明用于类型检查，不生成业务Lua实现。ws.types仅允许类型导入；ws.test仅在test profile的*.test.ws调用者中可用。'],
            'examples':[{'title':'完整声明','language':'wd','code':path.read_text()}],
            'sources':[('声明文件','../../language/sdk/'+name)]})
    for item in declarations:add('SDK类型声明',item)
    package=json.loads((ROOT/'extensions/ws-language/package.json').read_text())
    props=package['contributes']['configuration']['properties']
    settings=[]
    for name,prop in props.items():
        constraints=[]
        if 'enum' in prop:constraints.append('允许值：'+'、'.join('`'+str(value)+'`' for value in prop['enum'])+'。')
        if 'minimum' in prop or 'maximum' in prop:constraints.append('范围（含端点）：'+str(prop.get('minimum','无限制'))+'–'+str(prop.get('maximum','无限制'))+'。')
        if name.endswith('Ms'):constraints.append('单位：毫秒。')
        settings.append({'name':name,'type':str(prop.get('type',prop.get('enum'))),'required':False,
            'default':json.dumps(prop.get('default'),ensure_ascii=False),'description':prop['description']+' '+''.join(constraints)})
    add('编辑器与调试',{'id':'editor-ws-language','title':'WS Language · VSCode插件','status':'implemented','summary':'统一VSIX提供源码导航、EmmyLua风格文档、保存检查、构建、SDK提示和WS源码调试。',
      'description':['扩展关联.ws和.wd，通过无shell子进程调用ws check/build，并按schema_version=1读取JSON诊断。检查磁盘文件；编辑时取消旧检查，保存后重新检查。',
         '生成命令wsLanguage.runCurrentGenerator、runGenerator和stopGenerator显式运行/选择/停止生成。保存.gen.ws只执行ws check --gen；普通build与调试启动不触发生成。',
         '源码索引提供F12/Peek Definition、文档大纲、工作区符号搜索、引用查找、高亮、悬停、补全及调用参数提示；未保存内容参与导航，编译诊断继续检查已保存的文件。局部声明按作用域绑定，静态require按项目根和package.wd解析，不通过全局同名搜索猜测导入。',
         '文档采用EmmyLua的---摘要与---@param/return/class/field/type等标签；SDK生成相同风格的文档，显式WS类型优先，注释不改变编译语义、资源检查和导入权限。',
         '高亮语法继承固定MIT许可的Teal VSCode语法；编译使用WS自维护核心，不加载Teal或tl。编译、诊断和SDK索引为ws自己的实现，首版没有完整LSP类型推导。'],
      'params':settings,
      'examples':[{'title':'构建本地插件包','language':'sh','code':'BUILD_DIR=$(make -s print-build-dir)\nWS_VERSION=$(make -s print-version)\nmake vscode-language-extension\n# VSCode: Extensions: Install from VSIX...\n# 选择 "$BUILD_DIR/extensions/ws-language-$WS_VERSION.vsix"'}],
      'notes':['项目需package.wd归属；server不会因文件名自动变为test权限。工作区必须受信任。',
          '仓库launch通过${command:wsLanguage.defaultExecutable}选择本机build/<platform>/bin/ws；自定义BUILD填写显式查询路径，多根工作区使用带名称的workspaceFolder或显式路径。',
          '诊断列为UTF-8字节，插件转换为UTF-16；@sdk虚拟位置只映射到包内实际声明。',
          'WS行断点、单步、捕获源码和只读变量由ws-source-map-v1支持；未知行0，不提供完整列/表达式映射或活栈热更新。'],
      'sources':[('安装、命令及完整生命周期','../../extensions/ws-language/README.md'),('Lua调试插件','../../extensions/ws-lua-debug/README.md')]})
    for identity in ('vscode-debug-listener','vscode-ws-launch'):
        original=api[identity]
        add('编辑器与调试',dict(original,id='language-'+identity,title=original['name'],
            sources=[('完整运行时/IDE说明','../api/index.html#'+identity)]))
    return data,sdk,sections

def render():
    data,sdk,sections=load();nav=[];templates=[];catalog=[];total=0
    for number,(name,entries) in enumerate(sections.items()):
        section='chapter-'+str(number);links=[];cards=[]
        for entry in entries:
            links.append(f'<a href="#{esc(entry["id"])}" data-entry-link="{esc(entry["id"])}">{esc(entry["title"])}</a>')
            cards.append(card(entry));total+=1
            catalog.append({'id':entry['id'],'section':section,'title':entry['title'],'status':entry.get('status','implemented'),
                'text':' '.join([entry['title'],entry['summary'],SCOPES.get(entry.get('scope'),''),entry.get('signature',''),*entry.get('description',[]),*entry.get('notes',[])])})
        nav.append(f'<details data-nav-section="{section}"><summary><a href="#{esc(entries[0]["id"])}" data-chapter="{section}">{esc(name)}</a><span>{len(entries)}</span></summary><nav>{"".join(links)}</nav></details>')
        templates.append(f'<template data-chapter-template="{section}"><header class="system-heading"><p class="eyebrow">WS LANGUAGE REFERENCE</p><h2>{esc(name)}</h2><p>WS {esc(data["version"])} · {len(entries)} 个条目</p></header>{"".join(cards)}</template>')
    metadata={'entries':catalog,'sections':[{'id':'chapter-'+str(i),'title':name} for i,name in enumerate(sections)]}
    metadata_json=json.dumps(metadata,ensure_ascii=False,separators=(',',':')).replace('<','\\u003c')
    sources=[Path(__file__),ROOT/'VERSION',ROOT/'tools/ws_version.py',DOCS/'data/language.json',ROOT/'language/sdk/index.json',ROOT/'extensions/ws-language/package.json',DOCS/'assets/app.js',DOCS/'assets/extra.css',ROOT/'docs/api/assets/style.css']
    sources+=sorted((ROOT/'docs/api/data').glob('*.json'))+sorted((ROOT/'language/sdk').rglob('*.wd'))
    digest=hashlib.sha256(b''.join(p.read_bytes() for p in sources)).hexdigest()
    page=f'''<!doctype html><html lang="zh-CN"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><meta name="ws-language-digest" content="{digest}"><title>WS 语言参考 · {esc(data['version'])}</title><link rel="stylesheet" href="assets/style.css"></head><body>
<a class="skip-link" href="#content">跳到正文</a><header class="topbar"><button id="toggle-menu" type="button" aria-label="收起或展开目录" aria-controls="sidebar" aria-expanded="true">☰</button><a class="brand" href="#language-foundation"><span class="brand-mark">ws</span><span>WS 语言参考<small>LANGUAGE {esc(data['version'])} / LUA 5.5</small></span></a><div class="search-wrap"><label class="sr-only" for="search">搜索当前章节</label><input id="search" type="search" placeholder="搜索当前章节的语法、API、类型…"></div><a href="../api/index.html">运行时 API</a></header>
<aside class="sidebar" id="sidebar"><div class="language-scope"><strong>.ws → Lua</strong><p>由WS自维护编译核心处理，运行于ws；Teal仅作为fork来源记录。类型、框架规则和后续设计明确分开。</p><button id="fold-all" type="button">收起全部章节</button></div>{''.join(nav)}</aside>
<main class="main"><section class="language-intro"><p class="eyebrow">LANGUAGE / COMPILER / SDK</p><h1>把代码约束写进语言</h1><p>从语法、类型到module边界与编译产物。当前收录 {total} 个条目，其中 {sdk['api_count']} 个运行时接口具有WS声明；示例说明检查结果和运行时边界。</p><p class="muted">未初始化的基础类型变量具有默认值，复杂类型保持nil；当前WS核心仍保留显式nil赋值等宽松规则。WS源码行断点与只读变量已实现；完整列映射、严格非空与活栈热更新尚未实现。</p></section><div class="filterbar"><label for="chapter">章节</label><select id="chapter">{''.join(f'<option value="chapter-{i}">{esc(name)}</option>' for i,name in enumerate(sections))}</select><label for="status">状态</label><select id="status"><option value="all">全部</option>{''.join(f'<option value="{key}">{label}</option>' for key,label in LABELS.items())}</select><span id="count" role="status"></span></div><div id="content" tabindex="-1"></div><p id="empty" hidden>当前章节没有匹配条目。</p><footer class="page-footer"><a href="../../examples/ws_language/README.md">运行示例</a><a href="../../docs/design/ws_language_design.md">设计与演进</a><span>离线文档 · 不依赖CDN · SHA256 {digest[:12]}</span></footer></main>
{''.join(templates)}<script type="application/json" id="catalog">{metadata_json}</script><script src="assets/app.js"></script><noscript><div class="noscript">本地检索和章节切换需要JavaScript；内容已完整内嵌，不会请求网络。</div></noscript></body></html>'''
    css=(ROOT/'docs/api/assets/style.css').read_text()+'\n'+(DOCS/'assets/extra.css').read_text()
    return {'index.html':page,'assets/style.css':css},total

class Check(HTMLParser):
    def __init__(self):super().__init__();self.ids=set();self.links=[]
    def handle_starttag(self,tag,attrs):
        attrs=dict(attrs)
        if 'id' in attrs:
            if attrs['id'] in self.ids:raise ValueError('duplicate HTML id '+attrs['id'])
            self.ids.add(attrs['id'])
        if tag=='a' and 'href' in attrs:self.links.append(attrs['href'])
        if tag in {'script','link'}:
            value=attrs.get('src',attrs.get('href',''))
            if '://' in value:raise ValueError('offline page cannot depend on network assets')

def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--check',action='store_true');args=parser.parse_args()
    files,count=render();check=Check();check.feed(files['index.html'])
    for link in check.links:
        if link.startswith('#') and link[1:] not in check.ids:raise ValueError('missing anchor '+link)
        if '://' not in link and not link.startswith('#'):
            path=(DOCS/link.split('#')[0]).resolve()
            if not path.exists():raise ValueError('missing document link '+link)
    for name,text in files.items():
        path=DOCS/name
        if args.check:
            if not path.is_file() or path.read_text()!=text:raise ValueError(f'{path} is stale; run make language-docs')
        else:path.parent.mkdir(parents=True,exist_ok=True);path.write_text(text)
    api_count=json.loads((ROOT/'language/sdk/index.json').read_text())['api_count']
    print(f'WS language docs {"checked" if args.check else "generated"}: {count} entries; {api_count} SDK APIs covered')

if __name__=='__main__':
    try:main()
    except (ValueError,KeyError,OSError) as error:raise SystemExit('WS language documentation error: '+str(error))
