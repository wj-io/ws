# ide 实现文件与符号索引

基线 HEAD `9492372c896a1489b9218b21fe82fbe12fbb291b`；工作区文件哈希是本次同步捕获的实际字节。

符号为词法提取的定位辅助（含内部函数），不等同公开 API 或完整语义分析。完整接口契约见功能节点。

## .vscode/extensions.json

大小 69 字节；行数 3；SHA-256 `34c282770917dbfcea393931559359c7eefdaa8a23e9c1848f44f508e0ecdae1`。

## .vscode/launch.json

大小 560 字节；行数 15；SHA-256 `b72edda850a2e5a09472932069c720901ce2bfb542bec038b8953b2e69a3677e`。

## extensions/ws-language/LICENSE.teal

大小 1075 字节；行数 21；SHA-256 `feec99f56a0425fe09a9e19798621d8cbee4b22e0b8b394470c203ca1212e0b8`。

## extensions/ws-language/README.md

大小 25499 字节；行数 234；SHA-256 `50df8ebe572ea0d71762fdf678255cd15c416f7069b6dbcd3802a6fd57b17f15`。

## extensions/ws-language/UPSTREAM.json

大小 596 字节；行数 7；SHA-256 `59c1f55ba710dea43c6cec755ff80d5421cfda888d9eb40c54a49854674fe462`。

## extensions/ws-language/compiler.js

大小 11233 字节；行数 185；SHA-256 `2d3da69c57bab5e69bb28feeb0c3530cc96a9ea179c34bd90a5e1057dc6e6dd1`。

`hostBuildPlatform` L11；`hostBuildPlatform` L12；`defaultWorkspaceBinary` L18；`defaultWorkspaceBinary` L19；`safeSdkPath` L23；`safeSdkPath` L24；`normalizeSdkIndex` L29；`normalizeSdkIndex` L30；`inside` L54；`inside` L55；`invocation` L59；`sdkDiagnosticFile` L81；`sdkDiagnosticFile` L82；`parseResult` L100；`parseResult` L101；`runCompiler` L126；`runCompiler` L127

## extensions/ws-language/controller.js

大小 15675 字节；行数 268；SHA-256 `dffef7a063a2d6e2a9a2362d9535171b6b29d0b66f78b0628989ff36c4dcaf8d`。

`utf16Column` L6；`utf16Column` L7；`createController` L19；`createController` L20；`workspaceExecutable` L28；`refreshDiagnostics` L45；`settingsFor` L54；`validDocument` L72；`invalidate` L76；`publish` L86；`perform` L107；`schedule` L134；`check` L148；`build` L158；`generatorRequest` L177；`generate` L184

## extensions/ws-language/debugger.js

大小 12573 字节；行数 224；SHA-256 `251a499d75b9426863a65ae23b664166c0b957145e6fab889760ec358bafa4d3`。

`workspaceFor` L16；`workspaceFor` L17；`launchSettings` L24；`launchSettings` L25；`createWsDebugger` L52；`start` L82；`terminate` L93；`adapter` L104；`launch` L116

## extensions/ws-language/emmy.js

大小 12893 字节；行数 257；SHA-256 `b83976fbdb326805d10a495e899941c4c81c8b89c15bcb2a31f2a0b8b97d8de2`。

`quotedEnd` L19；`quotedEnd` L20；`balancedEnd` L29；`balancedEnd` L30；`typeEnd` L44；`typed` L90；`typed` L91；`splitTopLevel` L95；`splitTopLevel` L96；`named` L111；`named` L112；`normalizeLine` L123；`normalizeLine` L124；`parseDocumentation` L128；`parseDocumentation` L129；`documentationBlocks` L214；`documentationBefore` L248；`documentationBefore` L249

## extensions/ws-language/extension.js

大小 828 字节；行数 23；SHA-256 `c8f738eee31de834898728f7d9e8c6533e1bfb33847eac62aced782936053b82`。

`activate` L10；`activate` L11；`deactivate` L17；`deactivate` L18

## extensions/ws-language/language-configuration.json

大小 974 字节；行数 18；SHA-256 `fbfa46eac4191d3c205d3135fa222edfd070ee0c30bbd2e409663d245ece9a5e`。

## extensions/ws-language/navigation.js

大小 30879 字节；行数 526；SHA-256 `f19c8adfd0d83a99a328abed58603a5009e6535dd8bd8adc90decee67248f6cd`。

`modulePath` L16；`modulePath` L17；`position` L259；`position` L260；`parameterRanges` L264；`parameterRanges` L265；`registerNavigationProviders` L284；`registerNavigationProviders` L285

## extensions/ws-language/package.json

大小 8544 字节；行数 242；SHA-256 `ff1b5f144ecacc9c9543959688c8f63829b826bfbec48624d2a54e12b70158fb`。

## extensions/ws-language/sdk.js

大小 9940 字节；行数 180；SHA-256 `96c5f961a10efcf8a9ae61d34067e0cb70457325a83529480103d3f81920df93`。

`maskLiterals` L9；`imports` L38；`imports` L39；`aliasModule` L50；`aliasModule` L51；`normalizeIndex` L67；`normalizeIndex` L68；`moduleMembers` L71；`moduleMembers` L72；`sdkDirectory` L79；`sdkDirectory` L80；`registerSdkProviders` L87；`registerSdkProviders` L88

## extensions/ws-language/snippets.json

大小 2353 字节；行数 14；SHA-256 `1c97ef6c2abf094cc18d16c89e63585aeef35b909a64787871e41d9fb52620d8`。

## extensions/ws-language/symbols.js

大小 48565 字节；行数 886；SHA-256 `3c54cc45741dcb2003cbea8a71e7efbfde48e2d0c4425adea5bff424d36efd30`。

`lex` L9；`lex` L10；`packageInfo` L67；`packageInfo` L68；`analyze` L94；`analyze` L95；`createScope` L107；`docAt` L113；`symbol` L114；`lookup` L135；`scopeAt` L142；`closeScope` L147；`balanced` L148；`typeText` L157；`applyDocumentation` L173；`functionType` L209；`attach` L225；`parameterList` L248；`functionBody` L272；`importedAt` L298；`tableExpression` L311；`expression` L336；`localDeclaration` L385；`parseTypeAlias` L414；`parseRecord` L431；`parseFunctionDeclaration` L478；`assignment` L503；`parseIf` L542；`parseLoop` L560；`parseBlock` L586；`within` L607；`functionBoundary` L612；`stateAt` L616；`valueAt` L631；`memberAt` L635；`resolveReference` L643；`typeTarget` L650；`resolveMember` L658；`resolveChain` L689；`tokenIndexAt` L693；`chainAt` L704；`resolve` L712；`membersFor` L727；`completions` L745；`callAt` L765；`identity` L785；`references` L790；`exportSymbol` L862

## extensions/ws-language/syntaxes/ws.tmLanguage.json

大小 26437 字节；行数 1082；SHA-256 `8d49fe05343a7c467e75de10c6e46a18ca29bd4ccf83704e240d4fb22f3783f7`。

## tools/package_ws_language.py

大小 10187 字节；行数 172；SHA-256 `8af61ee8700833668bff9cf3f9389545dc84fffb75803d13fdefe0ece055f93f`。

`xml_bytes` L29；`sdk_members` L34；`build` L82
