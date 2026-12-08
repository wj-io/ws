`LUAI_TRY` L81；`luaD_seterrorobj` L112；`luaD_throw` L125；`luaD_throwbaselevel` L150；`luaD_rawrunprotected` L160；`luaD_errerr` L215；`luaD_checkminstack` L228；`relstack` L260；`correctstack` L277；`relstack` L299；`correctstack` L305；`luaD_reallocstack` L330；`luaD_growstack` L361；`stackinuse` L395；`luaD_shrinkstack` L419；`luaD_hook` L441；`luaD_hookcall` L478；`rethook` L496；`tryfuncTM` L525；`genmoveresults` L542；`moveresults` L563；`luaD_poscall` L607；`prepCallInfo` L630；`precallC` L644；`luaD_pretailcall` L671；`luaD_precall` L717；`ccall` L759；`luaD_call` L777；`luaD_callnoyield` L785；`finishpcallk` L806；`finishCcall` L839；`unroll` L868；`findpcall` L886；`resume_error` L901；`resume` L918；`precover` L957；`lua_resume` L968；`lua_isyieldable` L1003；`lua_yieldk` L1008；`closepaux` L1051；`luaD_closeprotected` L1061；`luaD_pcall` L1083；`checkmode` L1116；`f_parser` L1129；`luaD_anchorobj` L1164；`luaD_protectedparser` L1173

## vendor/lua/5.5.1/src/ldo.h

大小 3650 字节；行数 99；SHA-256 `4bb9b8353327a71bae9c5c59f00eea17beb6e11b8325df75af23dda89ae26725`。

## vendor/lua/5.5.1/src/ldump.c

大小 7900 字节；行数 307；SHA-256 `8571aa21018d50033e32ad2ee28ecf28db303125d472a8fdf6bb9bc57335d978`。

`dumpBlock` L52；`dumpAlign` L66；`dumpByte` L80；`dumpVarint` L95；`dumpSize` L105；`dumpInt` L110；`dumpNumber` L116；`dumpInteger` L127；`dumpString` L143；`dumpCode` L171；`dumpConstants` L181；`dumpProtos` L207；`dumpUpvalues` L216；`dumpDebug` L227；`dumpFunction` L254；`dumpHeader` L273；`luaU_dump` L288

## vendor/lua/5.5.1/src/lfunc.c

大小 9153 字节；行数 314；SHA-256 `033d3511a16e3c0947a69c12d47f54a7d48acf41060355e72779f6459c7f75f3`。

`luaF_newCclosure` L27；`luaF_newLclosure` L35；`luaF_initupvals` L48；`newupval` L65；`luaF_findupval` L87；`callclosemethod` L107；`checkclosemth` L127；`prepcallclosemth` L145；`luaF_newtbcupval` L172；`luaF_unlinkupval` L186；`luaF_closeupval` L197；`poptbclist` L216；`luaF_close` L230；`luaF_newproto` L243；`luaF_protosize` L270；`luaF_freeproto` L285；`luaF_getlocalname` L303

## vendor/lua/5.5.1/src/lfunc.h

大小 1699 字节；行数 65；SHA-256 `cfa1e9c22b0bb68098fbee66ed266de25f62d033bba9668d4618b9ee667c673e`。

## vendor/lua/5.5.1/src/lgc.c

大小 57890 字节；行数 1804；SHA-256 `fdbeb7246deebb353fc0d462a9712a7e34983b37340be4877c621535e3b1baa3`。

`objsize` L113；`getgclist` L163；`linkgclist_` L186；`clearkey` L209；`iscleared` L223；`luaC_barrier_` L246；`luaC_barrierback_` L268；`luaC_fix` L282；`luaC_newobjdt` L297；`luaC_newobj` L312；`reallymarkobject` L339；`markmt` L378；`markbeingfnz` L388；`remarkupvals` L406；`cleargraylists` L429；`restartcollection` L440；`genlink` L470；`traverseweakvalue` L487；`traversearray` L514；`traverseephemeron` L541；`traversestrongtable` L576；`getmode` L595；`traversetable` L608；`traverseudata` L631；`traverseproto` L646；`traverseCclosure` L661；`traverseLclosure` L672；`traversethread` L695；`propagatemark` L727；`propagateall` L743；`convergeephemerons` L755；`clearbykeys` L789；`clearbyvalues` L808；`freeupval` L829；`freeobj` L836；`sweeplist` L892；`sweeptolive` L915；`checkSizes` L935；`udata2finalize` L947；`dothecall` L962；`GCTM` L968；`callallpendingfinalizers` L999；`findlast` L1009；`separatetobefnz` L1023；`checkpointer` L1046；`correctpointers` L1056；`luaC_checkfinalizer` L1068；`setpause` L1122；`sweep2old` L1136；`sweepgen` L1172；`correctgraylist` L1227；`correctgraylists` L1260；`markold` L1276；`finishgencycle` L1292；`minor2inc` L1306；`checkminormajor` L1323；`youngcollection` L1335；`atomic2gen` L1389；`setminordebt` L1417；`entergen` L1428；`luaC_changemode` L1440；`fullgen` L1458；`checkmajorminor` L1471；`entersweep` L1504；`deletelist` L1516；`luaC_freeallobjects` L1529；`atomic` L1543；`sweepstep` L1588；`singlestep` L1617；`luaC_runtilstate` L1694；`incstep` L1710；`luaC_step` L1740；`fullinc` L1770；`luaC_fullgc` L1786

## vendor/lua/5.5.1/src/lgc.h

大小 9007 字节；行数 268；SHA-256 `cfc9ab1a6e1419793f1a2bcfc78b095781c024564dd6b6b5100a95015d507b7d`。

## vendor/lua/5.5.1/src/linit.c

大小 1529 字节；行数 63；SHA-256 `76225baba77ef9abfc8e06919cb83e34b7c6f65292a200bffa95513782984696`。

`luaL_openselectedlibs` L46

## vendor/lua/5.5.1/src/liolib.c

大小 22402 字节；行数 841；SHA-256 `7e941581f34a8443e4ffbe690e9ee68332c7431a3a27e1d35b2312437459241c`。

`l_checkmode` L39；`io_type` L162；`f_tostring` L176；`tofile` L186；`newprefile` L200；`aux_close` L213；`f_close` L221；`io_close` L227；`f_gc` L234；`io_fclose` L245；`newfile` L252；`opencheck` L260；`io_open` L268；`io_pclose` L283；`io_popen` L290；`io_tmpfile` L302；`getiofile` L310；`g_iofile` L320；`io_input` L337；`io_output` L342；`aux_lines` L365；`f_lines` L376；`io_lines` L388；`nextc` L440；`test2` L456；`readdigits` L466；`read_number` L479；`test_eof` L513；`read_line` L521；`read_all` L542；`read_chars` L555；`g_read` L568；`io_read` L619；`f_read` L624；`io_readline` L632；`g_write` L663；`io_write` L690；`f_write` L695；`f_seek` L702；`f_setvbuf` L722；`aux_flush` L735；`f_flush` L741；`io_flush` L746；`createmeta` L797；`io_noclose` L810；`createstdfile` L819；`luaopen_io` L832

## vendor/lua/5.5.1/src/ljumptab.h

大小 1694 字节；行数 114；SHA-256 `8acb9bb44752da9bb9e9923fc890416574ac2763b6631baccbdc8b1817133413`。

## vendor/lua/5.5.1/src/llex.c

大小 17843 字节；行数 604；SHA-256 `f24fe0ca1cd3c1050c8b229c26a4d31b4abd21bf3b352234efb6b0d7059e1c56`。

`save` L62；`luaX_init` L75；`luaX_token2str` L87；`txtToken` L104；`lexerror` L116；`luaX_syntaxerror` L124；`anchorstr` L135；`luaX_newstring` L156；`inclinenumber` L165；`luaX_setinput` L176；`check_next1` L208；`check_next2` L221；`read_numeral` L244；`skip_sep` L282；`read_long_string` L297；`esccheck` L336；`gethexa` L345；`readhexaesc` L352；`readutf8esc` L365；`utf8esc` L383；`readdecesc` L391；`read_string` L404；`llex` L467；`luaX_next` L588；`luaX_lookahead` L599

## vendor/lua/5.5.1/src/llex.h

大小 2535 字节；行数 93；SHA-256 `b40436d5a40165a4f7a4bd7a89dbac542fd6213a3a0c094646f4184b41eed36c`。

`RESERVED` L32

## vendor/lua/5.5.1/src/llimits.h

大小 9814 字节；行数 357；SHA-256 `c01c714288789cccda925195260460e506bc81506bacfa3f30a3bf159fa48576`。

## vendor/lua/5.5.1/src/lmathlib.c

大小 19049 字节；行数 765；SHA-256 `27336bfd629d7472dc6e0807a805483e2c8e30828257465e4f466559de7f6e4b`。

`math_abs` L30；`math_sin` L42；`math_cos` L48；`math_tan` L54；`math_asin` L60；`math_acos` L66；`math_atan` L72；`math_toint` L80；`pushnumint` L93；`math_floor` L102；`math_ceil` L113；`math_fmod` L124；`math_modf` L146；`math_sqrt` L163；`math_ult` L169；`math_log` L177；`math_exp` L199；`math_deg` L205；`math_rad` L211；`math_frexp` L217；`math_ldexp` L226；`math_min` L234；`math_max` L248；`math_type` L262；`rotl` L344；`nextrand` L348；`I2d` L379；`packI` L421；`Ishl` L429；`Ixor` L435；`Iadd` L441；`times5` L449；`times9` L454；`rotl` L459；`rotl1` L466；`nextrand` L476；`I2d` L506；`I2d` L529；`I2UInt` L539；`Int2I` L544；`project` L569；`math_random` L582；`setseed` L617；`math_randomseed` L631；`setrandfunc` L657；`math_cosh` L674；`math_sinh` L679；`math_tanh` L684；`math_pow` L689；`math_log10` L696；`luaopen_math` L752

## vendor/lua/5.5.1/src/lmem.c

大小 6245 字节；行数 215；SHA-256 `7a63908f22ac826f3eb6826bd106d4eed40a7df749da8a87c06713e980fad099`。

`firsttry` L69；`luaM_growaux_` L97；`luaM_shrinkvector_` L128；`luaM_toobig` L142；`luaM_free_` L150；`tryagain` L162；`luaM_realloc_` L176；`luaM_saferealloc_` L192；`luaM_malloc_` L201

## vendor/lua/5.5.1/src/lmem.h

大小 3435 字节；行数 96；SHA-256 `02656822c7d11b096ebcf718e061a57b108f7bf80ec4eaa4094191d6e30809af`。

## vendor/lua/5.5.1/src/loadlib.c

大小 22899 字节；行数 748；SHA-256 `234e1f3495fe86344ad9e3014b05f4f5a7b9e57370062c01c6b415add7efd9e9`。

`lsys_unloadlib` L104；`lsys_load` L109；`lsys_sym` L117；`setprogdir` L153；`pusherror` L170；`lsys_unloadlib` L180；`lsys_load` L185；`lsys_sym` L193；`lsys_unloadlib` L216；`lsys_load` L221；`lsys_sym` L228；`noenv` L261；`setpath` L274；`checkclib` L322；`freelib` L336；`createlibstr` L347；`addtoclib` L359；`lookforfunc` L384；`ll_loadlib` L405；`readable` L428；`getnextfilename` L441；`pusherrornotfound` L465；`searchpath` L475；`ll_searchpath` L502；`findfile` L516；`checkload` L528；`searcher_Lua` L539；`loadfunc` L556；`searcher_C` L574；`searcher_Croot` L582；`searcher_preload` L604；`findloader` L618；`ll_require` L650；`createsearcherstable` L703；`luaopen_package` L724

## vendor/lua/5.5.1/src/lobject.c

大小 24091 字节；行数 718；SHA-256 `c5bb25d52e84294289b34ed20f1004fa6ed9bf9a5012ccb81c67eba43163a48b`。

`luaO_ceillog2` L37；`luaO_codeparam` L62；`luaO_applyparam` L89；`intarith` L115；`numarith` L135；`luaO_rawarith` L151；`luaO_arith` L188；`luaO_hexavalue` L197；`isneg` L204；`lua_strx2number` L228；`l_str2dloc` L291；`l_str2d` L314；`l_str2int` L339；`luaO_str2num` L371；`luaO_utf8esc` L386；`tostringbuffFloat` L427；`luaO_tostringbuff` L449；`luaO_tostring` L464；`initbuff` L500；`pushbuff` L513；`clearbuff` L536；`addstr2buff` L549；`addnum2buff` L585；`luaO_pushvfstring` L596；`luaO_pushfstring` L662；`luaO_chunkid` L682

## vendor/lua/5.5.1/src/lobject.h

大小 24519 字节；行数 865；SHA-256 `c38f2c001065e03b238f1d8f814346bfa00a54183720604f1b2d42bce08b305f`。

## vendor/lua/5.5.1/src/lopcodes.c

大小 4805 字节；行数 131；SHA-256 `fc4036555d17e68bbf4d49de9e0762c0da42886ad7caed10cc9862ed7926ba18`。

`luaP_isIT` L120

## vendor/lua/5.5.1/src/lopcodes.h

大小 14193 字节；行数 444；SHA-256 `46e41e9cadc08527139b3bda14f321d3e2c196eb6aedabfe4fdf21b2ee5f201d`。

`OpMode` L36；`builds` L403

## vendor/lua/5.5.1/src/lopnames.h

大小 1169 字节；行数 105；SHA-256 `1e6c0113507fbcae4255281cce5bf32b589be49fd90d4a3dd3c31d15bb68d0eb`。

## vendor/lua/5.5.1/src/loslib.c

大小 11861 字节；行数 432；SHA-256 `3ed70ea013b0c7a5a758db435f76fe5a99e87f07ea02ed19b2012fb728f8aa13`。

`os_execute` L143；`os_remove` L157；`os_rename` L164；`os_tmpname` L172；`os_getenv` L183；`os_clock` L189；`setfield` L212；`setboolfield` L222；`setallfields` L233；`getboolfield` L246；`getfield` L254；`checkoption` L275；`l_checktime` L294；`os_date` L305；`os_time` L348；`os_difftime` L374；`os_setlocale` L384；`os_exit` L396；`luaopen_os` L428

## vendor/lua/5.5.1/src/lparser.c

大小 65674 字节；行数 2193；SHA-256 `918436a59eb67e22e08cc0aede69926a9af9ee106c97ce6bd9568b05c728a8c6`。

`error_expected` L68；`errorlimit` L74；`luaY_checklimit` L87；`testnext` L95；`check` L107；`checknext` L116；`check_match` L130；`str_checkname` L143；`init_exp` L152；`codestring` L159；`codename` L166；`registerlocalvar` L175；`new_varkind` L194；`new_localvar` L211；`getlocalvardesc` L226；`reglevel` L236；`luaY_nvarstack` L250；`localdebuginfo` L258；`init_var` L273；`check_readonly` L286；`adjustlocalvars` L328；`removevars` L346；`searchupvalue` L360；`allocupvalue` L370；`newupvalue` L382；`searchvar` L414；`markupval` L451；`marktobeclosed` L463；`singlevaraux` L476；`buildglobal` L502；`buildvar` L520；`singlevar` L538；`adjust_assign` L547；`jumpscopeerror` L580；`closegoto` L597；`findlabel` L626；`newlabelentry` L640；`newgotoentry` L663；`createlabel` L678；`solvegotos` L696；`enterblock` L720；`undefgoto` L737；`leaveblock` L745；`addprototype` L768；`codeclosure` L792；`open_func` L799；`close_func` L829；`block_follow` L866；`statlist` L877；`fieldsel` L889；`yindex` L900；`recfield` L938；`closelistfield` L957；`lastlistfield` L969；`listfield` L985；`field` L992；`maxtostore` L1019；`constructor` L1030；`setvararg` L1061；`parlist` L1067；`body` L1105；`explist` L1127；`funcargs` L1140；`primaryexp` L1198；`suffixedexp` L1220；`simpleexp` L1257；`getunopr` L1312；`getbinopr` L1323；`subexpr` L1377；`expr` L1407；`block` L1422；`check_conflict` L1448；`storevartop` L1487；`restassign` L1501；`cond` L1531；`gotostat` L1541；`breakstat` L1550；`checkrepeated` L1568；`labelstat` L1576；`whilestat` L1586；`repeatstat` L1605；`exp1` L1635；`fixforjump` L1648；`forbody` L1662；`fornum` L1688；`forlist` L1710；`forstat` L1737；`test_then_block` L1755；`ifstat` L1770；`localfunc` L1784；`getvarattribute` L1796；`checktoclose` L1813；`localstat` L1821；`getglobalattribute` L1865；`checkglobal` L1879；`initglobal` L1897；`globalnames` L1918；`globalstat` L1934；`globalfunc` L1950；`globalstatfunc` L1965；`funcname` L1975；`funcstat` L1989；`exprstat` L2002；`retstat` L2020；`statement` L2052；`mainfunc` L2153；`luaY_parser` L2171

## vendor/lua/5.5.1/src/lparser.h

大小 7118 字节；行数 197；SHA-256 `0e39ceb3cef13bc8d2d5843f9d0da59289261288dd459ed53ede8441b4ff080b`。

## vendor/lua/5.5.1/src/lprefix.h

大小 828 字节；行数 45；SHA-256 `626785d4eda75e9435f0ac21a780ae3b11f8b27dc36934e637a5c2305f906531`。

## vendor/lua/5.5.1/src/lstate.c

大小 11248 字节；行数 425；SHA-256 `19335bd0c9c3ea691cf0cbadcae4b40c08116aa8477bf661c7fa951e5874af1e`。

`luaE_setdebt` L61；`luaE_extendCI` L71；`freeCI` L93；`luaE_shrinkCI` L109；`luaE_checkcstack` L136；`luaE_incCstack` L144；`resetCI` L151；`stack_init` L163；`freestack` L177；`init_registry` L191；`f_luaopen` L212；`preinit_thread` L230；`luaE_threadsize` L251；`close_state` L260；`lua_newthread` L278；`luaE_freethread` L305；`luaE_resetthread` L315；`lua_closethread` L329；`lua_newstate` L341；`lua_close` L396；`luaE_warning` L403；`luaE_warnerror` L413

## vendor/lua/5.5.1/src/lstate.h

大小 15983 字节；行数 451；SHA-256 `62ec82249a387c48dadccbdc39b28fd50b3e25462aaa2564c9eb32d1060ca8f0`。

## vendor/lua/5.5.1/src/lstring.c

大小 9726 字节；行数 353；SHA-256 `440700ccb68929ae30339b0837c5e8063e53760a6ce65dca281d9d8e8ffde559`。

`luaS_eqstr` L44；`luaS_hash` L53；`luaS_hashlongstr` L61；`tablerehash` L72；`luaS_resize` L95；`luaS_clearcache` L120；`luaS_init` L133；`luaS_sizelngstr` L149；`createstrobj` L167；`luaS_createlngstrobj` L179；`luaS_remove` L190；`growstrtab` L200；`internshrstr` L214；`luaS_newlstr` L249；`luaS_new` L269；`luaS_newudata` L286；`f_newext` L311；`luaS_newextlstr` L318；`luaS_normstr` L344

## vendor/lua/5.5.1/src/lstring.h

大小 2100 字节；行数 73；SHA-256 `11174f9fb1a140afb2bad7b44471add3d143eb4fa6f249614fd5958211831f9b`。

## vendor/lua/5.5.1/src/lstrlib.c

大小 58316 字节；行数 1900；SHA-256 `a8de67c6e3dfb773fdc0a599f887f559864a7061c1e633ec48a4e093fbd5dd72`。

`str_len` L40；`posrelatI` L56；`getendpos` L72；`str_sub` L85；`str_reverse` L97；`str_lower` L109；`str_upper` L122；`str_rep` L139；`str_byte` L166；`str_char` L184；`writer` L211；`str_dump` L227；`tonum` L259；`trymt` L279；`arith` L290；`arith_add` L299；`arith_sub` L303；`arith_mul` L307；`arith_mod` L311；`arith_pow` L315；`arith_div` L319；`arith_idiv` L323；`arith_unm` L327；`check_capture` L388；`capture_to_close` L397；`classend` L405；`match_class` L429；`matchbracketclass` L449；`singlematch` L472；`matchbalance` L488；`max_expand` L508；`min_expand` L523；`start_capture` L536；`end_capture` L550；`match_capture` L561；`match` L572；`lmemfind` L675；`get_onecapture` L704；`push_onecapture` L728；`push_captures` L738；`nospecials` L749；`prepstate` L763；`reprepstate` L776；`str_find_aux` L782；`str_find` L828；`str_match` L833；`gmatch_aux` L847；`gmatch` L863；`add_s` L880；`add_value` L915；`str_gsub` L951；`adddigit` L1026；`num2straux` L1034；`lua_number2strx` L1066；`addquoted` L1132；`quotefloat` L1161；`addliteral` L1185；`get2digits` L1220；`checkformat` L1235；`getformat` L1255；`addlenmod` L1273；`str_format` L1283；`digit` L1457；`getnum` L1459；`getnumlimit` L1476；`initheader` L1488；`getoption` L1498；`getdetails` L1551；`packint` L1584；`copywithendian` L1605；`str_pack` L1617；`str_packsize` L1723；`unpackint` L1752；`str_unpack` L1778；`createmetatable` L1878；`luaopen_string` L1895

## vendor/lua/5.5.1/src/ltable.c

大小 43200 字节；行数 1355；SHA-256 `a271ba45de53d05c7b47cf8ad86628f2c35c85e920c9d29f6c7e133c5b7664f2`。

`hashint` L145；`l_hashfloat` L168；`mainpositionTV` L188；`mainpositionfromnode` L226；`equalkey` L252；`getgeneric` L291；`checkrange` L310；`keyinarray` L333；`findindex` L343；`luaH_next` L361；`sizehash` L388；`freehash` L393；`computesizes` L446；`countint` L470；`arraykeyisempty` L479；`numusearray` L488；`numusehash` L521；`concretesize` L544；`resizearray` L563；`setnodevector` L602；`reinserthash` L637；`exchangehashpart` L658；`reinsertOldSlice` L675；`clearNewSlice` L693；`luaH_resize` L715；`luaH_resizearray` L750；`rehash` L761；`luaH_new` L798；`luaH_size` L810；`luaH_free` L821；`getfreepos` L828；`insertkey` L858；`newcheckedkey` L901；`luaH_newkey` L913；`getintfromhash` L928；`hashkeyisempty` L944；`finishnodeget` L950；`luaH_getint` L958；`luaH_Hgetshortstr` L974；`luaH_getshortstr` L990；`Hgetlongstr` L995；`Hgetstr` L1003；`luaH_getstr` L1011；`luaH_get` L1019；`retpsetcode` L1048；`finishnodeset` L1056；`rawfinishnodeset` L1066；`luaH_psetint` L1076；`psetint` L1082；`luaH_psetshortstr` L1097；`luaH_psetstr` L1123；`luaH_pset` L1131；`luaH_finishset` L1153；`luaH_set` L1195；`luaH_setint` L1206；`hash_search` L1239；`binsearch` L1271；`newhint` L1283；`luaH_getn` L1301；`luaH_mainposition` L1351

## vendor/lua/5.5.1/src/ltable.h

大小 6449 字节；行数 184；SHA-256 `d7d9b827572f379f13d928ec805b8f11b9a93762b8a258cf7aacb14f1e208f4b`。

## vendor/lua/5.5.1/src/ltablib.c

大小 13295 字节；行数 429；SHA-256 `4bde576ca5012b03161d4bf38b4d8fc2aab1bbed1993eb6e629620f1f5eb0f4c`。

`checkfield` L37；`checktab` L47；`tcreate` L64；`tinsert` L74；`tremove` L104；`tmove` L128；`addfield` L160；`tconcat` L169；`tpack` L194；`tunpack` L207；`set2` L264；`sort_comp` L274；`partition` L297；`choosePivot` L333；`auxsort` L344；`sort` L397；`luaopen_table` L425

## vendor/lua/5.5.1/src/ltm.c

大小 11398 字节；行数 364；SHA-256 `86e85bbb147f63fbbc67dc451f401fe4bb9b7ecc8c05e003f664dfe9717d860b`。

`luaT_init` L38；`luaT_gettm` L60；`luaT_gettmbyobj` L71；`luaT_objtypename` L91；`luaT_callTM` L103；`luaT_callTMres` L119；`callbinTM` L138；`luaT_trybinTM` L150；`luaT_tryconcatTM` L173；`luaT_trybinassocTM` L180；`luaT_trybiniTM` L189；`luaT_callorderTM` L200；`luaT_callorderiTM` L210；`createvarargtab` L231；`buildhiddenargs` L255；`luaT_adjustvarargs` L272；`luaT_getvararg` L292；`getnumargs` L321；`luaT_getvarargs` L338

## vendor/lua/5.5.1/src/ltm.h

大小 3058 字节；行数 105；SHA-256 `f4d164a3b22632bbf2ef27e20f89d5a808ccafc9e69d861d81a65c159e5ce341`。

## vendor/lua/5.5.1/src/lua.c

大小 23870 字节；行数 794；SHA-256 `17ce8e73dd3586b84076ceaad9d638887723a1c60945c6ee086d723a6e61453f`。

`setsignal` L52；`lstop` L70；`laction` L83；`print_usage` L90；`l_message` L117；`report` L127；`msghandler` L142；`docall` L161；`print_version` L175；`createargtable` L191；`dochunk` L203；`dofile` L209；`dostring` L214；`dolibrary` L224；`pushargs` L251；`handle_script` L264；`collectargs` L293；`runargs` L356；`no_getenv` L386；`handle_luainit` L392；`lua_readline` L485；`lua_saveline` L496；`lua_freeline` L503；`lua_initreadline` L515；`get_prompt` L554；`incomplete` L574；`pushline` L588；`addreturn` L609；`checklocal` L621；`multiline` L638；`loadline` L661；`l_print` L681；`doREPL` L698；`pmain` L731；`main` L777

## vendor/lua/5.5.1/src/lua.h

大小 16674 字节；行数 547；SHA-256 `5e00319e803893f4310b1206394c80b82f03f42609b40ceb306d92a6740d828e`。

## vendor/lua/5.5.1/src/lua.hpp

大小 218 字节；行数 10；SHA-256 `6623b8596b2689d85734a233596c591b34e814fccd4776da0a20f5b8d3e23ee7`。

## vendor/lua/5.5.1/src/luac.c

大小 15412 字节；行数 733；SHA-256 `53df5c02cfe8f6f347d02a355e3c3a5378998b1e2999fda40fcd0f80ea33dbd6`。

`fatal` L43；`cannot` L49；`usage` L55；`doargs` L77；`reader` L127；`combine` L144；`writer` L163；`pmain` L169；`main` L197；`PrintString` L221；`PrintType` L266；`PrintConstant` L295；`PrintCode` L335；`PrintHeader` L678；`PrintDebug` L698；`PrintFunction` L726

## vendor/lua/5.5.1/src/luaconf.h

大小 20345 字节；行数 756；SHA-256 `1e617ae6f206d701018941b64ed61851da4ffc3573a0f96b73ebe64e340bfb5d`。

## vendor/lua/5.5.1/src/lualib.h

大小 1593 字节；行数 65；SHA-256 `ca847f045256db26a03a654c60ca4db567fc63a54679bba4233114f0c3d532d1`。

## vendor/lua/5.5.1/src/lundump.c

大小 10916 字节；行数 421；SHA-256 `4567fbd6689304ae675337805ddb5d13ecda6df0323655bf498978da1a93862c`。

`error` L45；`loadBlock` L57；`loadAlign` L64；`getaddr_` L76；`loadByte` L88；`loadVarint` L97；`loadSize` L111；`loadInt` L116；`loadNumber` L122；`loadInteger` L129；`loadString` L145；`loadCode` L187；`loadConstants` L205；`loadProtos` L247；`loadUpvalues` L268；`loadDebug` L283；`loadFunction` L326；`checkliteral` L344；`numerror` L353；`checknumsize` L359；`checknumformat` L365；`checkHeader` L377；`luaU_undump` L395

## vendor/lua/5.5.1/src/lundump.h

大小 904 字节；行数 40；SHA-256 `7b752cdfbb9d3f476209615b265bb58e51184e5577da7cc02caa449a441912d3`。

## vendor/lua/5.5.1/src/lutf8lib.c

大小 8583 字节；行数 294；SHA-256 `7c44f0b2a6ce5f54991baa1bcb643bf563e2dcd7a59be0cd0b0eefe0936ea04a`。

`u_posrelat` L38；`utf8_decode` L52；`utflen` L90；`codepoint` L120；`pushutfchar` L149；`utfchar` L159；`byteoffset` L181；`iter_aux` L231；`iter_auxstrict` L252；`iter_auxlax` L256；`iter_codes` L261；`luaopen_utf8` L288

## vendor/lua/5.5.1/src/lvm.c

大小 61743 字节；行数 1978；SHA-256 `632ca1fc6400301e3b11195d4830e948e6b4a50b6262187307eb8afe1f769c22`。

`l_strton` L91；`luaV_tonumber_` L108；`luaV_flttointeger` L126；`luaV_tointegerns` L142；`luaV_tointeger` L157；`forlimit` L181；`forprep` L214；`floatforloop` L273；`luaV_finishget` L291；`luaV_finishset` L334；`l_strcmp` L397；`LTintfloat` L432；`LEintfloat` L449；`LTfloatint` L466；`LEfloatint` L483；`LTnum` L499；`LEnum` L521；`lessthanothers` L543；`luaV_lessthan` L555；`lessequalothers` L565；`luaV_lessequal` L577；`luaV_equalobj` L588；`copy2buff` L674；`luaV_concat` L690；`luaV_objlen` L737；`luaV_idiv` L772；`luaV_mod` L792；`luaV_modf` L810；`luaV_shiftl` L824；`pushclosure` L840；`luaV_finishOp` L861；`luaV_execute` L1204

## vendor/lua/5.5.1/src/lvm.h

大小 4067 字节；行数 136；SHA-256 `9a8f5f3189ee4835a0e12bca3023315fa373c161a77812ce92cdea90a92d4a17`。

## vendor/lua/5.5.1/src/lzio.c

大小 1809 字节；行数 89；SHA-256 `9495c7396d04a857e4e6ae917a72ab6906855d30f7dc851527a87cc16d01fcc1`。

`luaZ_fill` L24；`luaZ_init` L39；`checkbuffer` L50；`luaZ_read` L63；`luaZ_getaddr` L79

## vendor/lua/5.5.1/src/lzio.h

大小 1503 字节；行数 67；SHA-256 `e9be4389ffa2936e462bc39e11de0341c5b14a99ee83f7f5e1683c52c9c2d675`。

## vendor/lua/fixes/0b29f408433e92953cc72b1d3e06c7ac8139e439.diff

大小 2857 字节；行数 82；SHA-256 `8c6488733b69a9d5bdd748b260afd6d1be822e6ba1387c4fb00da8c2eb60fc6b`。

## vendor/lua/fixes/15b2a78106f85a3f8ef2efe5683148d9dad84b33.diff

大小 3675 字节；行数 109；SHA-256 `93cee4efc89cc4256b2a139ff4c2512e17ca87f753ec7a05ea4263951625791a`。

## vendor/lua/fixes/b35736b9d71182bae67492af2a387b3f6e89fd05.diff

大小 1545 字节；行数 41；SHA-256 `f61b145b98e0f8ab44b60b214516940e90072979ee1dd4f7b0e5540c0fb87e8a`。

## vendor/lua/fixes/e8533201cd2448d668c9b64758fc44205544b27f.diff

大小 2269 字节；行数 55；SHA-256 `44a1f755b5c1cf5ce4f4af1b1729aec129e20cb877035a140dd8071805b129d3`。

## vendor/lua/upstream.lock

大小 11031 字节；行数 137；SHA-256 `7ce8e6b2a08aec52c60c783a062244f6815d05b2a4157c0ede1272775aa3ee2c`。
