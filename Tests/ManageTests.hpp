#pragma once
#include "../Core/Engine.hpp"
#include <cassert>
#include <iostream>
#include <random>

inline void testManage(const pya::Lexicon& lex) {
    using namespace pya;
    Personal p;
    const std::string legacy="PYA1 1\nshijian\t事件\t2\nEND 1\n";
    assert(p.restore(legacy) && p.snapshot()==legacy);
    assert(p.add("xt","XTASTE") && p.add("pya","PinYinAnything"));
    assert(p.add("pr","Pull Request") && p.add("llm","本地 LLM 推理 🚀"));
    assert(p.add("shijian","实践") && p.pin("shijian","事件"));
    assert(lex.lookup("xt",&p).front()=="XTASTE");
    assert(lex.lookup("pr",&p).front()=="Pull Request");
    assert(lex.lookup("llm",&p).front()=="本地 LLM 推理 🚀");
    assert(lex.lookup("shijian",&p).front()=="事件");
    assert(p.unpin("llm","本地 LLM 推理 🚀"));
    auto list=lex.lookup("llm",&p);
    assert(list.size()>1 && list[0]=="LLM" && list[1]=="本地 LLM 推理 🚀");
    assert(p.pin("shijian","实践") && lex.lookup("shijian",&p).front()=="实践");
    assert(p.unpin("shijian","实践") && !p.unpin("shijian","实践"));
    assert(p.erase("shijian","实践") && !p.erase("shijian","实践"));
    assert(lex.lookup("shijian",&p).front()=="事件");
    assert(p.erase("shijian","事件") && lex.lookup("shijian",&p).front()=="时间");
    assert(p.add("ab","自动") && !p.add("ab","自动"));
    Fragment f;
    for (int i=0;i<5;++i) assert(!p.confirm("ab","自动",f,0,i));
    p.pause(true);
    auto snapshot=p.snapshot();
    for (int i=0;i<4;++i) assert(!p.confirm("shijian","事件",f,0,i));
    assert(p.snapshot()==snapshot && lex.lookup("pya",&p).front()=="PinYinAnything");
    Personal q;
    assert(q.restore(snapshot) && q.paused() && q.snapshot()==snapshot);
    q.enable(false);
    auto hidden=lex.lookup("pya",&q);
    assert(std::find(hidden.begin(),hidden.end(),"PinYinAnything")==hidden.end());
    q.enable(true);
    assert(q.paused());
    q.pause(false);
    assert(q.confirm("shijian","事件",f,0,1));
    assert(q.pin("shijian","事件"));
    for (auto word:{"","\t","a\nb","  "," \r","a\x1b","x\xe2\x80\xae","x\xc0\xaf","x\xed\xa0\x80"}) {
        assert(!q.add("bad",word));
    }
    assert(!q.add("Ab","a") && !q.add("a1","a") && !q.add(std::string(65,'a'),"a"));
    assert(!q.add("a",std::string(257,'x')));
    auto old=q.snapshot();
    for (const std::string& bad:std::vector<std::string>{
        old.substr(0,old.size()-1),old+old,std::string(Personal::byteLimit+1,'a'),
        "PYA2 1 0\na\tword\t0\t1\na\tword\t0\t0\nEND 2\n",
        "PYA2 1 0\na\tname\t0\t1\na\tword\t0\t1\nEND 2\n",
        "PYA2 1 0\na\tword\t0\t1\nEND 0\n"}) {
        assert(!q.restore(bad) && q.snapshot()==old);
    }
    for (std::size_t i=0;i<Personal::capacity+10;++i) {
        std::string key="x";
        for(auto v=i;v;v/=26) key+=char('a'+v%26);
        for (int n=0;n<2;++n) q.confirm(key,"学",f,SIZE_MAX,n);
    }
    assert(q.isPinned("shijian","事件") && lex.lookup("xt",&q).front()=="XTASTE");
    assert(p.restore(q.snapshot()) && p.snapshot()==q.snapshot());
    Personal full;
    for (std::size_t i=0;i<Personal::manualLimit;++i)
        assert(full.add("same","Shortcut "+std::to_string(i)));
    assert(!full.add("same","overflow") && full.size()==Personal::manualLimit);
    assert(full.erase("same","Shortcut 0") && full.add("same","replacement"));
    assert(lex.lookup("same",&full).front()=="replacement");
    assert(p.restore(full.snapshot()));
    p.clear();
    assert(p.size()==0 && p.snapshot()=="PYA1 1\nEND 0\n");
    std::cout<<"Legacy, pins, removal, pause, shortcuts and capacity checks passed\n";
}

// Exercise canonical parsing under mutations and a fully protected, full store.
inline void testDictionaryBounds() {
    using namespace pya;
    Personal p;
    std::mt19937 rng(7731);
    assert(p.add("xt","XTASTE"));
    assert(p.add("model","本地推理 🚀"));
    auto bytes=p.snapshot();
    for(int i=0;i<15000;++i){
        auto item=bytes;
        auto n=rng()%item.size();
        switch(rng()%4) {
        case 0: item[n]=char(rng()%256); break;
        case 1: item.insert(n,1,char(rng()%256)); break;
        case 2: item.erase(n,1); break;
        default:item.resize(n);break;
        }
        if(p.restore(item)) {
            assert(p.snapshot()==item);
            assert(p.restore(bytes));
        } else assert(p.snapshot()==bytes);
    }
    // Hiding a candidate shown away from its stored place must not give two
    // words one place. Such a dictionary could not be loaded again.
    Personal order;
    order.enable(true);
    assert(order.customize("shi",{"是","时","事","十","使","市"},1,2,0,6));
    std::vector<std::string> fewer{"是","使","十","市"};
    order.arrange("shi",fewer);
    assert(order.dismiss("shi",fewer[3],true,3) && p.restore(order.snapshot()));
    assert(order.dismiss("shi","时",true,0) && p.restore(order.snapshot()));
    assert(p.restore(bytes));
    Personal full;
    Fragment f;
    for (int i=0;i<4096;i++){
        std::string key(36,'a');
        for(int n=i,j=0;n;n/=26,++j)key[j]=char('a'+n%26);
        for(int n=0;n<2;++n)full.confirm(key,"甲乙丙丁戊己",f,SIZE_MAX,n);
        assert(full.pin(key,"甲乙丙丁戊己"));
    }
    for(int i=0;i<512;++i){
        std::string key(64,'a');key[0]+=i%26;key[1]+=i/26;
        assert(full.add(key,std::string(256,'y')));
    }
    assert(full.size()==4608);
    for(int n=0;n<2;++n)assert(!full.confirm("xin","新",f,SIZE_MAX,n));
    auto saved=full.snapshot();
    assert(saved.size()<=Personal::byteLimit && p.restore(saved) && p.snapshot()==saved);
    std::cout<<"15000 mutations; 4608 protected records; "<<saved.size()<<" bytes restored\n";
}
