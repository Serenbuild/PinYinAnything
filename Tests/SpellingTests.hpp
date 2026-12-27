#pragma once
#include "../Core/Engine.hpp"
#include <cassert>
#include <iostream>
#include <set>
inline void testSpelling(pya::Lexicon& lex) {
    auto check=[&](std::string key,std::string expected) {
        auto choices=lex.lookup(key);
        auto it=std::find(choices.begin(),choices.end(),expected);
        if (it==choices.end() || it-choices.begin()>=5) {
            std::cerr<<"Missing top five for "<<key<<": "<<expected<<'\n';
            assert(false);
        }
        assert(std::set<std::string>(choices.begin(),choices.end()).size()==choices.size());
    };
    check("nihoa","你好");
    check("mingtain","明天");
    check("shurfa","输入法");
    check("shurufax","输入法"); // extra key
    check("shurifa","输入法"); // i neighbors u
    check("nihso","你好");
    check("xiexiee","谢谢");
    check("chanpn","产品");
    check("xqpingshen","需求评审");
    check("xuqpshen","需求评审");
    check("shuruf","输入法");
    check("jiekouwd","接口文档");
    check("nhaosj","你好世界");
    check("xuqiuping","需求评审");
    auto off=lex.lookup("lanjin");
    assert(std::find(off.begin(),off.end(),"南京")==off.end());
    lex.setFuzzy(true);
    check("lanjin","南京");
    check("zinenti","智能体");
    assert(lex.lookup("nihao").front()=="你好");
    lex.setFuzzy(false);
    assert(lex.lookup("lanjin")==off);
    pya::Session s;
    for(char c:std::string("nihoa")) s.key(c,lex);
    assert(s.key('\r',lex).commit=="nihoa");
    for(char c:std::string("nihoa")) s.key(c,lex);
    assert(s.key(' ',lex).commit=="你好");
    for(char c:std::string("nihoa")) s.key(c,lex);
    assert(s.key(27,lex).commit.empty() && s.raw().empty());
    assert(lex.lookup("ni'hoa").empty());
    assert(lex.lookup("zyxxzzxxzy").empty());
    std::cout<<"Spelling and raw input checks passed\n";
}
