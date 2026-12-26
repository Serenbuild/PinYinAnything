#pragma once
#include "../Core/Engine.hpp"
#include <cassert>
#include <iostream>
#include <chrono>

void testPersonal(const pya::Lexicon& lex) {
    using namespace pya;
    ShiftTap tap;
    for (int key:{56,60}) {
        assert(!tap.flags(key,true,false,1) && tap.flags(key,false,false,1.1));
        tap.flags(key,true,false,1);
        tap.cancel(); // Shift+letter or a focus change
        assert(!tap.flags(key,false,false,1.1));
        assert(!tap.flags(key,true,true,1) && !tap.flags(key,false,false,1.1));
        assert(!tap.flags(key,true,false,1) && !tap.flags(key,false,false,2));
    }
    tap.flags(56,true,false,1);
    tap.flags(60,true,false,1.1);
    assert(!tap.flags(56,true,false,1.2) && !tap.flags(60,false,false,1.3));

    Personal prefs;
    Fragment last;
    assert(!prefs.confirm("shijian","事件",last,0,1));
    assert(prefs.snapshot().find("事件")==std::string::npos);
    assert(prefs.confirm("shijian","事件",last,2,2));
    assert(lex.lookup("shijian",&prefs).front()=="事件");
    auto archive=prefs.snapshot();
    Personal reload;
    assert(reload.restore(archive) && reload.size()==1);
    assert(lex.lookup("shijian",&reload).front()=="事件");
    assert(!reload.restore("PYA1 1\nbad\tABC\t2\nEND 1\n"));
    assert(!reload.restore(archive.substr(0,archive.size()-2)));
    assert(!reload.restore(archive+archive) && reload.snapshot()==archive);
    reload.enable(false);
    assert(lex.lookup("shijian",&reload).front()=="时间");
    assert(!reload.confirm("shijian","实践",last,0,1));
    assert(prefs.restore(reload.snapshot()) && !prefs.enabled());
    prefs.enable(true);
    assert(lex.lookup("shijian",&prefs).front()=="事件");
    prefs.clear();
    assert(!prefs.size() && prefs.snapshot().find("事件")==std::string::npos);
    for (const auto& bad:{"abc","123","测试。","🚀","API","这里有超过六个字",""}) {
        assert(!prefs.confirm("ceshi",bad,last,0,1));
        assert(!prefs.confirm("ceshi",bad,last,0,2));
    }
    assert(!prefs.size());
    for (int n=0;n<2;++n) {
        last={};
        prefs.confirm("xing","星",last,0,1);
        prefs.confirm("zhou","舟",last,1,2);
    }
    assert(lex.lookup("xingzhou",&prefs).front()=="星舟");
    assert(lex.lookup("woxihuanxingzhou",&prefs).front()=="我喜欢星舟");
    for (int n=0;n<2;++n) {
        last={};
        prefs.confirm("xing","星",last,0,1);
        prefs.confirm("guang","光",last,3,2);
        prefs.confirm("dian","点",last,4,12);
    }
    assert(!prefs.find("xingguang") && !prefs.find("guangdian"));
    for (int n=0;n<2;++n) {
        prefs.confirm("tian","天",last,0,1);
        prefs.enable(false);
        prefs.enable(true);
        prefs.confirm("kong","空",last,1,2);
    }
    assert(!prefs.find("tiankong"));

    for (auto test:std::vector<std::pair<std::string,std::string>>{
        {"jiekou","接口"},{"xuqiupingshen","需求评审"},{"yanshoubiaozhun","验收标准"},
        {"banbenhuitui","版本回退"},{"huiduceshi","灰度测试"},{"jiekouwendang","接口文档"},
        {"tishici","提示词"},{"damoxing","大模型"},{"shangxiawenchuangkou","上下文窗口"},
        {"jiansuozengqiangshengcheng","检索增强生成"},{"duomotai","多模态"},
        {"jiekouliantiao","接口联调"},{"api","API"},{"llm","LLM"},{"aizhinengti","AI 智能体"},
        {"github","GitHub"},{"rust","Rust"},{"swift","Swift"},{"cpp","C++"},
        {"jiantou","→"},{"duigou","✓"},{"budengyu","≠"},{"ai","爱"}}) {
        Session s;
        for (char c:test.first) s.key(c,lex);
        auto actual=s.key(' ',lex).commit;
        if (actual!=test.second) std::cerr<<"case failed: "<<test.first<<" got "<<actual<<std::endl;
        assert(actual==test.second);
    }
    for (auto key:{"weixiao","ai","huojian","xiexie"}) {
        auto v=lex.lookup(key);
        assert(v.size()>1);
    }
    assert(lex.lookup("weixiao")[1]=="😊" && lex.lookup("ai")[1]=="AI");
    Session s;
    for (char c:std::string("emoji=")) s.key(c,lex);
    assert(s.key('1',lex).commit=="🥰");

    for (std::size_t i=0;i<Personal::capacity;++i) {
        std::string key="aa";
        key+=char('a'+i%26);
        key+=char('a'+i/26%26);
        key+=char('a'+i/676);
        for (int j=0;j<2;++j) prefs.confirm(key,"词",last,SIZE_MAX,0);
    }
    assert(prefs.size()<=Personal::capacity && prefs.size()>=1920 && reload.restore(prefs.snapshot()));
    std::cout<<"Personal dictionary, Shift, technical terms and symbol checks passed\n";
    if (std::getenv("PYA_BENCH")) {
        using namespace std::chrono;
        std::vector<double> samples;
        for (int i=0;i<100;++i) {
            for (auto key:{"shurufa","weixiao","api","pinyin","nihao","shijian","shangxiawenchuangkou","woxianghenitaolunyixia"}) {
                Session current;
                for(char c:std::string(key)) {
                    auto start=steady_clock::now();
                    current.key(c,lex,&reload);
                    samples.push_back(duration<double,std::micro>(steady_clock::now()-start).count());
                }
            }
        }
        std::sort(samples.begin(),samples.end());
        std::cout<<"Engine only: "<<samples.size()<<" keys, "<<reload.size()<<" stored terms, P95 "
                 <<samples[samples.size()*95/100]<<" us\n";
    }
}
