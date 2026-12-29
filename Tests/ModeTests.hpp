#pragma once
#include "Cell.hpp"
#include "../Core/Bridge.h"
#include "../Core/Modes.hpp"
inline void testModes() {
    using List=std::vector<std::string>;
    auto figure=[](const std::string& typed,const List& expected) {
        const auto list=pya::figure(typed);
        assert(list.size()>=expected.size() && std::equal(expected.begin(),expected.end(),list.begin()));
    };
    figure("123",{"一百二十三","壹佰贰拾叁元整","壹佰贰拾叁"});
    figure("10010",{"一万零一十","壹万零壹拾元整"});
    figure("120000005",{"一亿二千万零五"});
    figure("1234567890123456",{"一千二百三十四万五千六百七十八亿九千零一十二万三千四百五十六"});
    figure("1234.05",{"一千二百三十四点零五","壹仟贰佰叁拾肆元零伍分"});
    figure("(1+2)*3/4",{"2.25","(1+2)*3/4=2.25"});
    figure("0.1+0.2",{"0.3"});
    figure("100*8.5%",{"8.5"});
    figure("2024/2/29",{"2024年2月29日","2024-02-29","二〇二四年二月二十九日","星期四"});
    figure("2",{"v2","二"});
    for (auto bad:{"","1/0","1.","1..2","2026.2.30","(1","1+","12345678901234567"}) assert(pya::figure(bad).empty());
    pya::Lexicon lex("Data");
    lex.clock=[] { return std::time_t(1798545600); }; // 29 December 2026, noon UTC
    auto has=[&](const std::string& key,const std::string& text) {
        const auto list=lex.lookup(key);
        return std::find(list.begin(),list.begin()+std::min<long>(3,long(list.size())),text)-list.begin();
    };
    assert(has("rq","2026-12-29")==2 || has("rq","2026-12-30")==2);
    assert(lex.lookup("xq")[0]=="星期" && lex.lookup("xq")[1].rfind("星期",0)==0);
    assert(has("uyutian","畬")<3 && has("ushuishuishui","淼")==0 && has("unvxian","娴")==0);
    auto check=[&](const std::string& keys,const std::string& expected,bool quick=false,pya::Paging paging=pya::Paging::standard) {
        pya::Session s;
        s.configure(5,false,quick,paging);
        std::string out;
        for (char c:keys) {
            auto r=s.key(c,lex);
            out+=r.commit;
            if (!r.handled) out+=c;
        }
        if (out!=expected) { std::cerr<<keys<<": "<<out<<" instead of "<<expected<<"\n"; std::abort(); }
    };
    check("shenji[","审"); check("shenji]","计"); check("shen]","什】");
    check("[nihao]","【你好】"); check("[nihao] shenji]","【你好】 计");
    check("v123 ","一百二十三"); check("v2 ","v2 "); check("v0.3.0 ","v0.3.0 ");
    check("v1+2*3 ","7"); check("v2ray ","v2ray "); check("v-model","v-model");
    check("usage ","usage "); check("user ","user "); check("nihao;","你好；"); check("xi'an ","西安");
    check("shijian;","事件",true); check("shijian'","实践",true);
    check("shi.. ","实",false,pya::Paging::commas); check("shi.,, ","是， ",false,pya::Paging::commas);
    check("shi]] ","实",false,pya::Paging::brackets); check("nihao[ ","你好",false,pya::Paging::brackets);

    // Imported words rank below everyday ones and leave without a trace.
    auto* e=pya_create("Data");
    auto* s=pya_session();
    auto offers=[&](const std::string& keys,const std::string& word) {
        pya_reset(s);
        for (char c:keys) pya_press(s,e,static_cast<unsigned char>(c));
        for (int i=0;i<pya_count(s);++i) if (word==pya_candidate(s,i)) return i;
        return -1;
    };
    auto stage=[&](const std::string& bytes) {
        const char* out=pya_stage_cells(e,reinterpret_cast<const uint8_t*>(bytes.data()),bytes.size(),nullptr);
        return std::string(out ? out : "");
    };
    const auto file=cellFile("测试词库",{{"qiong'qi'lou","琼奇楼"},{"shi'jian","时鉴"},{"shen'ji","审计"},{"shi'jian","错"}});
    assert(offers("qiongqilou","琼奇楼")<0);
    const auto text=stage(file);
    assert(text.find("审计")==std::string::npos && text.find("琼奇楼")!=std::string::npos); // Already bundled.
    pya_finish_cells(e,false);
    assert(!pya_cell_lists(e) && offers("qiongqilou","琼奇楼")<0);
    assert(stage(file)==text);
    pya_finish_cells(e,true);
    assert(pya_cell_lists(e)==1 && pya_cell_words(e,0)==2 && std::string(pya_cell_title(e,0))=="测试词库");
    assert(offers("qiongqilou","琼奇楼")==0 && offers("qql","琼奇楼")>=0 && offers("shijian","时鉴")>0);
    assert(offers("shijian","时间")==0 && !pya_size(e));
    assert(!stage(file).empty()); // The same title replaces, so nothing doubles.
    pya_finish_cells(e,true);
    assert(pya_cell_lists(e)==1);
    assert(!pya_stage_cells(e,nullptr,0,"没有") && pya_stage_cells(e,nullptr,0,"测试词库"));
    pya_finish_cells(e,true);
    assert(!pya_cell_lists(e) && offers("qiongqilou","琼奇楼")<0);
    assert(pya_restore_cells(e,reinterpret_cast<const uint8_t*>(text.data()),text.size()) && offers("qiongqilou","琼奇楼")==0);
    assert(!pya_restore_cells(e,reinterpret_cast<const uint8_t*>(text.data()),text.size()-2) && pya_cell_lists(e)==1);
    // Nothing worked out is learned or rearranged.
    offers("v123","");
    assert(!pya_stage_candidate(s,e,1,0));
    offers("uyutian","");
    assert(pya_press(s,e,'2') && *pya_commit(s) && !pya_learnable(s));
    pya_release(s);
    pya_destroy(e);
    std::cout<<"Dates, sums, components, word parts and imported lists passed\n";
}
