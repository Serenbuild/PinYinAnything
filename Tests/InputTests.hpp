#pragma once
#include "../Core/Engine.hpp"
#include <cassert>
#include <iostream>

inline void testInput(const pya::Lexicon& lex) {
    // Reproduce the two paths in the host: handled commits and passthrough.
    auto check=[&](std::string keys, std::string expected) {
        pya::Session s;
        std::string text;
        for (char c:keys) {
            auto result=s.key(c,lex);
            if (!result.handled) text+=c;
            else text+=result.commit;
        }
        if (text!=expected || !s.raw().empty()) {
            std::cerr<<"Unexpected output for "<<keys<<": "<<text<<" pending "<<s.raw()<<'\n';
            assert(false);
        }
    };
    for (auto raw:{"3.14","127.0.0.1:8080","10:30","v0.3.0","gpt4","gpt-4",
                  "github.com","nihoa.com","xqpingshen.org","app.swift","chatgpt.com",
                  "qwen3.8","user.name@example.com","github.com/org/test?a=1&b=2","https://example.org:8080/a?q=2",
                  "user@example.com","localhost:8080","Qwen3.8","zzzx ","zzzx!",
                  "zzzx4","nihaoA","v0.4.0 ","api2","api1.test","llm3.2","gpu4","vscode2",
                  "baidu.com","zhihu.com","weixin.qq.com","taobao.com/item?id=3",
                  "/usr/local/bin/swift","~/Library/Application","--version",
                  "snake_case","camelCase()","api(x)","api=2","git@github.com:repo",
                  "https://nihao.com","git+ssh://example.org/test","src/main.swift"}) check(raw,raw);
    // Beyond the limit further letters are ignored, never dumped as raw text.
    check(std::string(200,'q')+"\r",std::string(pya::limit,'q'));
    const std::string sentence="womenjintianzaibangongshilitaolunleyixiaguanyuxiangmudejinzhanqingkuang";
    assert(sentence.size()>64);
    check(sentence+"\r",sentence);
    // Keys that select nothing keep a Chinese composition on screen.
    for (std::string stray:{"-","6","9","0","-60"}) check("nihao"+stray+" ","你好");
    check("nihao"+std::string(200,'=')+"\033","");
    check("shijian"+std::string(200,'=')+std::string(200,'-')+"1","时间");
    // One letter and Space gives the most common character.
    check("w d z s ","我的在是");
    check("w,","我，");
    check("w2","为");
    for (auto raw:{"c++","c#","k8s","p0","3w ","10k ","5g ","i "}) check(raw,raw);
    check("3ge ","3个");
    // Arrows and emoji share the first page with ordinary words.
    check("shang5xia5zuo5you5","↑↓←→");
    check("you ","有");
    check("ku4","😭");
    // Symbols finish the first candidate and Chinese input goes on.
    for (std::string mark:{"~","/","{","}","*","+","%","&","|","#"})
        check("nihao"+mark+"women ","你好"+mark+"我们");
    check("haha~haode ","哈哈~好的");
    // Punctuation that Chinese text needs, alone and after a candidate.
    check("\"nihao\"","“你好”");
    check("<shijie>^_","《世界》……——");
    check("[nihao]$","【你好】￥");
    check("nihao_shijie ","你好——世界");
    check("@zhangsan ","@张三");
    // Ranges after a number go on in Chinese.
    check("3-4tian ","3-4天");
    check("10~20ge ","10~20个");
    check("1/2","1/2");
    check("2026-12-29","2026-12-29");
    // An unfinished last syllable already has candidates.
    check("wom ","我们");
    check("nih,","你好，");
    check("xiaw ","下午");
    for (auto raw:{"hello ","docker ","zzzx ","test ","es6","and/","and ","set ","log ","app.js"}) check(raw,std::string(raw)=="docker " ? "Docker" : std::string(raw)=="and " ? "and" : std::string(raw)=="set " ? "set" : std::string(raw)=="log " ? "log" : raw);
    // Everyday words that used to be missing.
    check("shenji ","审计");
    check("renmen ","人们");
    check("wangshang ","网上");
    check("laoshi ","老师");
    check("woxianqushuijiaole ","我先去睡觉了");
    // Front words and characters stay reachable by paging.
    check("nihaoshijie4 ","你好世界");
    check("nihaoshijie4\b\033","");
    check("lue ","略");
    check("celue ","策略");
    check("nuedai ","虐待");
    // Short terms must work through the actual keystroke and space path.
    check("hq ","唤起");
    check("xqy ","详情页");
    check("jxtj ","继续推进");
    check("zdsb ","自动识别");
    check("zdshibie ","自动识别");
    check("xqdy ","需求调研");
    check("shice ","实测");
    check("yiban ","一般");
    check("yiban2","一版");
    check("zidonghuanhang ","自动换行");
    check("hanggao ","行高");
    check("diaoyonggongju ","调用工具");
    check("shenjibaogao ","审计报告");
    check("fugai ","覆盖");
    check("changyong ","常用");
    check("xuanci ","选词");
    check("changyongci ","常用词");
    check("huidi ","灰底");
    check("lanzi ","蓝字");
    check("kanbuqing ","看不清");
    check("zhejuhua ","这句话");
    check("mbf ","没办法");
    check("sgpy ","搜狗拼音");
    check("xcc ","选词窗");
    check("cyc ","常用词");
    check("kanbq ","看不清");
    check("hangju ","行距");
    check("pianyi ","便宜");
    check("huankuan ","还款");
    check("shiyong ","使用");
    check("jiantou1","→");
    check("jiantou5","箭头");
    check("xian5","西安");
    check("nihao.","你好。");
    check("nihao,shijie!","你好，世界！");
    check("nihao1","你好");
    check("weixiao2","😊");
    check("ai2","AI");
    check("api2,nihao ","api2，你好");
    check("baidu ","百度");
    check("githubcangku.","GitHub 仓库。");
    check("api ","API");
    check("yongapidiaoyong ","用 API 调用");
    check("githubcangku ","GitHub 仓库");
    check("llmtuili ","LLM 推理");
    check("swiftbanben ","Swift 版本");
    check("yonggithubguanlidaima ","用 GitHub 管理代码");
    check("yongopenaiapi ","用 OpenAI API");
    check("yong'MySDK2'diaoyong ","用 MySDK2 调用");
    check("yong'MySDK2'diaoyong\r","yong'MySDK2'diaoyong");
    check("yong'AI'kaifa ","用 AI 开发");
    check("yong'Api'kaifa.","用 Api 开发。");
    check("woaini ","我爱你");
    check("qingjianchajson ","请检查 JSON");
    check("yongchatgptxiedaima ","用 ChatGPT 写代码");
    check("qingdakai'FooBar2 ","请打开 FooBar2");
    check("yong'MyApp'bianji ","用 MyApp 编辑");
    check("bianji2","变基");
    // Twenty additional mixed-input commits, frozen after the first evaluation.
    check("qinggengxinmacos ","请更新 macOS");
    check("qingfasongapikaifawendang ","请发送 API 开发文档");
    check("yongvscodebianjiwenjian ","用 VS Code 编辑文件");
    check("qingxiugaijsonpeizhi ","请修改 JSON 配置");
    check("qingjianchagithubcangku ","请检查 GitHub 仓库");
    check("qingbaocunyamlwenjian ","请保存 YAML 文件");
    check("qingchongqidocker ","请重启 Docker");
    check("qingdaorucsv ","请导入 CSV");
    check("qingdakaixcode ","请打开 Xcode");
    check("qinganzhuangpython ","请安装 Python");
    check("yongswiftxiechengxu ","用 Swift 写程序");
    check("yongcodexxiufubug ","用 Codex 修复 Bug");
    check("yongllmshengchengdaima ","用 LLM 生成代码");
    check("yongclaudexiewendang ","用 Claude 写文档");
    check("yongopenaiapishengcheng ","用 OpenAI API 生成");
    check("yong'MySDK3'kaifa ","用 MySDK3 开发");
    check("zhichiioshemacos ","支持 iOS 和 macOS");
    check("mcpfuwuqi ","MCP 服务器");
    check("bushuqwenmoxing ","部署 Qwen 模型");
    check("jianchagpushiyong ","检查 GPU 使用");
    std::cout<<"20 mixed Chinese and technical phrase commits passed\n";
    check("github.com nihao ","github.com 你好");
    check("3.14,nihao ","3.14，你好");
    check("2026nian ","2026年");
    check("github.com,nihao ","github.com，你好");
    const std::string left(1,PYA_KEY_LEFT),right(1,PYA_KEY_RIGHT),home(1,PYA_KEY_HOME);
    const std::string split(6,PYA_KEY_LEFT);
    check("niho"+left+"a ","你好");
    check("nihaao"+left+"\b ","你好");
    check("nixhao"+home+right+right+char(PYA_KEY_DELETE)+" ","你好");
    check("nihao"+home+left+"\b"+char(PYA_KEY_END)+right+char(PYA_KEY_DELETE)+" ","你好");
    check("nihaoshijie"+split+"  ","你好世界");
    check("nihao'shijie"+split+"1 ","你好世界");
    check("nihaoshijie"+split+", ","你好，世界");
    check("nihaoshijie"+split+"\r","nihaoshijie");
    check("nihaoshijie"+split+" \033","");
    // A chosen prefix returns to pinyin before any committed text is touched.
    check("nihaoshijie"+split+" "+std::string(6,'\b')+" ","你好");
    check("nihaoshijie"+split+" "+std::string(6,'\b')+std::string(5,'\b'),"");
    check("nihaoshijie"+split+" "+home+"\b"+char(PYA_KEY_END)+" ","你好世界");
    check("nihao'shijie"+split+" "+home+"\b"+char(PYA_KEY_END)+"\r","nihao'shijie");
    check("nihaoshijie"+split+" \r","你好shijie");
    check("nihao"+left+"@","niha@o");
    // A mark goes with the front part instead of splitting the raw pinyin.
    check("nihao"+left+left+left+"\" ","你“好");
    check("nihao"+left+left+left+"/ ","你/好");
    // Undoing a part with a quotation mark, or cancelling, gives its turn back.
    check("nihao"+left+left+left+"\"\b\b\b\"","你“");
    check("nihao"+left+left+left+"\"\x1b\"","“");
    // Nothing is left behind a trailing separator, so the word is complete.
    check("nihao'"+left+" ","你好");
    check(std::string("nihao")+char(PYA_KEY_PAGE_DOWN)+char(PYA_KEY_PAGE_UP)+" ","你好");
    pya::Session a,b;
    for (char c:std::string("github.")) a.key(c,lex);
    assert(b.key('.',lex).commit=="。");
    a.clear();
    assert(a.key('.',lex).commit=="。");
    // Nor does Backspace in a new document undo a mark from the last one.
    a.restart();
    a.key('"',lex);
    a.restart();
    a.key('\b',lex);
    assert(a.key('"',lex).commit=="“");
    std::cout<<"Literal, numeric, punctuation and shortcut checks passed\n";
}
