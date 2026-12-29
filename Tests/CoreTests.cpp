#include "ShortWords.hpp"
#include "ManageTests.hpp"
#include "Generated.hpp"
#include "SpellingTests.hpp"
#include "InputTests.hpp"
#include "Baseline.hpp"
#include "ModeTests.hpp"
#include "BridgeTests.hpp"
#include "PersonalTests.hpp"
#include "../Core/Engine.hpp"
#include <cassert>
#include <iostream>
#include <random>
#include <set>
using namespace pya;
int main() {
    bool rejected=false;
    try { Lexicon bogus("missing-directory"); } catch (const std::runtime_error&) { rejected=true; }
    assert(rejected);
    Lexicon lex("Data");
    testPersonal(lex);
    testManage(lex);
    testDictionaryBounds();
    testBridge();
    testModes();
    testCandidateEdits();
    testLearning();
    testInput(lex);
    testSpelling(lex);
    if (std::getenv("PYA_BENCH")) testGenerated(lex);
    if (!testBaseline(lex)) return 1;
    if (!testContext(lex)) return 1;
    if (!testShortWords(lex)) return 1;
    if (!testLexicon(lex)) return 1;
    const std::pair<std::string,std::string> examples[]={
        {"dangqian","当前"},{"fan'an","翻案"},{"pi'ao","皮袄"},{"ji'ang","激昂"},{"ni","你"},{"hao","好"},{"wo","我"},{"shi","是"},{"xian","先"},{"xi'an","西安"},
        {"nihao","你好"},{"ni'hao","你好"},{"nh","你好"},{"nhsj","你好世界"},
        {"zg","中国"},{"shurufa","输入法"},{"pysrf","拼音输入法"},{"zhongwen","中文"},
        {"zhongguo","中国"},{"nvhai","女孩"},{"lvse","绿色"},{"yinhang","银行"},
        {"xingwei","行为"},{"chongqing","重庆"},{"yinyue","音乐"},{"shuijiao","睡觉"},
        {"beijing","北京"},{"woaini","我爱你"},{"shijie","世界"},{"zaijian","再见"},
        {"woaibeijing","我爱北京"},{"woxianghuijia","我想回家"},{"woshizhongguoren","我是中国人"},
        {"jintiantianqihenhao","今天天气很好"},{"nanjingshichangjiangdaqiao","南京市长江大桥"},
        {"wozaiceshi","我在测试"},{"zhongwenpinyinshurufa","中文拼音输入法"}
    };
    int failures=0;
    for(auto& item:examples) {
        auto c=lex.lookup(item.first);
        if(c.empty() || c.front()!=item.second) {
            std::cerr<<"Fixture "<<item.first<<" failed: "<<(c.empty()?"none":c.front())<<"\n";
            ++failures;
        }
        assert(std::set<std::string>(c.begin(),c.end()).size()==c.size());
    }
    if (failures) return 1;
    for (auto bad:{"","'","1","n''i","ni'","ni!hao","n'i","zzz","NI","你"})
        assert(lex.lookup(bad).empty());
    assert(lex.lookup(std::string(limit+1,'a')).empty());
    Session s,t;
    auto type=[&](const std::string& raw){ for(char c:raw) assert(s.key(c,lex).handled); };
    type("nihao");
    assert(t.raw().empty());
    assert(s.key(' ',lex).commit=="你好" && s.raw().empty());
    type("nihao");
    assert(s.key(',',lex).commit=="你好，");
    assert(s.key('?',lex).commit=="？");
    type("pin");
    auto next=s.choices().at(5);
    type("=");
    assert(s.offset()==5);
    assert(s.key('1',lex).commit==next);
    type("ni");
    auto second=s.choices().at(1);
    assert(s.key('2',lex).commit==second);
    type("ni=-");
    assert(s.offset()==0);
    type("haox\b");
    assert(s.raw()=="nihao");
    assert(s.key('\r',lex).commit=="nihao");
    type("zzzx");
    assert(s.key(' ',lex).commit=="zzzx " && s.raw().empty());
    type("zzzx");
    assert(s.key(27,lex).handled && s.raw().empty());
    assert(!s.key(' ',lex).handled && !s.key('1',lex).handled && !s.key('A',lex).handled);
    s.clear();
    type("ni");
    s.clear();
    assert(s.choices().empty() && s.raw().empty() && !s.key(' ',lex).handled);
    type(std::string(limit,'q'));
    assert(s.raw().size()==limit);
    s.clear();
    // Paging to the end always reaches every character of the first syllable.
    for (std::string raw:{"nihaoshijie","chenmushi","shijian","jintianwanshangqunaer","wom"}) {
        type(raw);
        std::string head=raw.substr(0,raw=="chenmushi" ? 4 : raw=="shijian" || raw=="jintianwanshangqunaer" ? 3 : 2);
        const std::set<std::string> have(s.choices().begin(),s.choices().end());
        for (const auto& word:lex.lookup(head)) if (word.size()==3 && !have.count(word)) {
            std::cerr<<raw<<" cannot reach "<<word<<"\n";
            return 1;
        }
        s.clear();
    }
    std::mt19937 rng(42);
    std::string keys="abcdefghijklmnopqrstuvwxyz''=-1234567890 \r\b\033\t\031,.?\"<_";
    for (char c:{PYA_KEY_HOME,PYA_KEY_END,PYA_KEY_LEFT,PYA_KEY_RIGHT,PYA_KEY_DELETE,
                 PYA_KEY_PAGE_UP,PYA_KEY_PAGE_DOWN}) keys+=c;
    for (int i=0;i<20000;++i) {
        auto result=s.key(keys[rng()%keys.size()],lex);
        assert(s.raw().size()<=limit);
        assert(s.offset()%pageSize==0);
        assert(!s.offset() || s.offset()<s.choices().size());
        assert(s.choices().empty() || s.offset()+s.focus()<s.choices().size());
        assert(s.cursor()<=s.raw().size() && s.selectionLength()<=s.raw().size());
        if(s.raw().empty()) assert(s.choices().empty() && !s.cursor());
        if(!result.commit.empty() && !s.raw().empty())
            assert(s.cursor()==s.raw().size() && (s.choices().empty() || s.reading()==s.raw()));
    }
    std::cout<<std::size(examples)<<" top choices, session checks and 20000 seeded keystrokes passed\n";
}
