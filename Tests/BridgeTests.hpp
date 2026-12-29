#pragma once
#include <algorithm>
#include <iostream>
#include <vector>
#include "../Core/Bridge.h"
#include <cassert>
#include <string>
inline void testBridge() {
    assert(!pya_create("missing-directory"));
    auto* e=pya_create("Data");
    auto *s=pya_session(), *other=pya_session();
    assert(e && s && other && pya_page_size()==5 && pya_limit()==128);
    auto type=[&](const std::string& keys) {
        for (auto c:keys) assert(pya_press(s,e,c));
    };
    assert(!pya_shift(s,56,true,false,1) && pya_shift(s,56,false,false,1.2));
    type("githubcangku ");
    assert(std::string(pya_commit(s))=="GitHub 仓库" && !pya_learnable(s));
    type("yong'MySDK2'diaoyong ");
    assert(std::string(pya_commit(s))=="用 MySDK2 调用" && !pya_learnable(s));
    assert(!pya_size(e));
    type("weixiao");
    assert(std::string(pya_raw(other)).empty());
    assert(!pya_candidate(s,-1) && !pya_candidate(s,pya_count(s)));
    type("2");
    assert(std::string(pya_commit(s))=="😊" && !pya_learnable(s));
    for (int n=0;n<2;++n) {
        type("shijian2");
        assert(std::string(pya_commit(s))=="事件" && pya_learnable(s));
        assert(pya_confirm(s,e,-1,n)==(n==1));
        assert(!pya_learnable(s));
    }
    assert(pya_size(e)==1);
    std::string snapshot=pya_snapshot(e);
    pya_clear(e);
    assert(!pya_size(e));
    assert(pya_restore(e,reinterpret_cast<const uint8_t*>(snapshot.data()),snapshot.size()));
    type("shijian");
    assert(std::string(pya_candidate(s,0))=="事件");
    pya_reset(s);
    pya_enable(e,false);
    type("shijian");
    assert(std::string(pya_candidate(s,0))=="时间");
    type("\r");
    assert(!pya_learnable(s));
    pya_reset(s);
    pya_enable(e,true);
    pya_clear(e);
    for (int i=0;i<2;++i) {
        type("shijianshijie");
        type(std::string(6,PYA_KEY_LEFT));
        assert(pya_cursor(s)==7 && pya_selection_length(s)==7);
        type("2");
        assert(!*pya_commit(s) && !pya_learnable(s));
        assert(std::string(pya_prefix(s))=="事件" && std::string(pya_raw(s))=="shijie");
        type(" ");
        assert(std::string(pya_commit(s))=="事件世界" && !*pya_prefix(s) && pya_learnable(s));
        // Both picks are learned together, only after the host took the text.
        assert(pya_confirm(s,e,-1,i)==(i==1));
        pya_reset(s);
    }
    assert(std::string(pya_snapshot(e))=="PYA1 1\nshijian\t事件\t2\nshijie\t世界\t2\nEND 2\n");
    // A prefix that was undone or cancelled teaches nothing.
    pya_clear(e);
    for (int i=0;i<3;++i) {
        type("shijianshijie"+std::string(6,PYA_KEY_LEFT)+"2"+std::string(6,'\b'));
        assert(!*pya_prefix(s) && std::string(pya_raw(s))=="shijian");
        type(" ");
        assert(std::string(pya_commit(s))=="时间");
        pya_reset(s);
        type("shijianshijie"+std::string(6,PYA_KEY_LEFT)+"2\033");
        assert(!*pya_commit(s) && !*pya_prefix(s) && !pya_learnable(s) && !pya_confirm(s,e,-1,i));
    }
    assert(!pya_size(e));
    // Everyday words fill gaps and never replace an existing choice.
    const std::string own="PYA1 1\nxiansheng\t西安\t2\nEND 1\n";
    assert(pya_restore(e,reinterpret_cast<const uint8_t*>(own.data()),own.size()));
    const int added=pya_stage_common(e);
    assert(added>200 && pya_size(e)==1);
    pya_finish_edit(e,true);
    assert(pya_size(e)==1+added && !pya_stage_common(e));
    type("erji ");
    assert(std::string(pya_commit(s))=="耳机");
    type("xiansheng");
    assert(std::string(pya_candidate(s,0))=="西安");
    pya_reset(s);
    assert(pya_restore(e,reinterpret_cast<const uint8_t*>(snapshot.data()),snapshot.size()));
    type("github.");
    assert(std::string(pya_commit(s))=="github." && !pya_learnable(s));
    assert(!pya_press(s,e,'c') && !*pya_raw(s));
    pya_reset(s);
    type("v0");
    assert(std::string(pya_commit(s))=="v0" && !pya_learnable(s));
    pya_reset(s);
    type("nihoa ");
    assert(std::string(pya_commit(s))=="你好" && !pya_learnable(s));
    assert(!pya_confirm(s,e,-1,2));
    assert(pya_stage_edit(e,PYA_ADD,"pr","Pull Request"));
    assert(pya_staged_snapshot(e) && pya_size(e)==1);
    pya_finish_edit(e,false);
    assert(!pya_staged_snapshot(e) && pya_size(e)==1);
    assert(pya_stage_edit(e,PYA_ADD,"pr","Pull Request"));
    pya_finish_edit(e,true);
    type("pr ");
    assert(std::string(pya_commit(s))=="Pull Request" && !pya_learnable(s));
    type("pr.");
    assert(std::string(pya_commit(s))=="pr.");
    pya_reset(s);
    type("pr");
    assert(pya_stage_edit(e,PYA_FORGET,"pr","Pull Request"));
    pya_finish_edit(e,true);
    assert(!pya_press(s,e,' ') && !*pya_commit(s)); // Stale clients cannot commit removed entries.
    assert(pya_stage_edit(e,PYA_PAUSE,"",""));
    pya_finish_edit(e,true);
    assert(pya_paused(e));
    type("shijian ");
    assert(std::string(pya_commit(s))=="事件" && !pya_learnable(s));
    assert(pya_stage_import(e,reinterpret_cast<const uint8_t*>(snapshot.data()),snapshot.size()));
    pya_finish_edit(e,true);
    assert(pya_paused(e) && pya_enabled(e));
    auto before=std::string(pya_snapshot(e));
    assert(!pya_stage_import(e,reinterpret_cast<const uint8_t*>(snapshot.data()),snapshot.size()-1));
    pya_finish_edit(e,true);
    assert(before==pya_snapshot(e));
    pya_release(s);
    pya_release(other);
    pya_destroy(e);
}

inline void testCandidateEdits() {
    auto e=pya_create("Data");
    auto s=pya_session(), other=pya_session();
    assert(e && s && other);
    auto type=[&](const std::string& keys) {
        for (auto key:keys) assert(pya_press(s,e,key));
    };
    auto list=[&]() {
        std::vector<std::string> values;
        for (int i=0;i<pya_count(s);++i) values.emplace_back(pya_candidate(s,i));
        return values;
    };
    auto edit=[&](int from,int to) {
        assert(pya_stage_candidate(s,e,from,to) && pya_staged_snapshot(e));
        pya_finish_edit(e,true);
        assert(pya_refresh(s,e) && !*pya_commit(s));
    };
    for (char key:std::string("shi")) assert(pya_press(other,e,key));
    type("shi");
    auto initial=list();
    assert(initial.size()>10 && !pya_customized(s,e));
    for (auto i:{-3,1,5,50}) assert(!pya_stage_candidate(s,e,1,i));
    assert(pya_stage_candidate(s,e,4,0));
    pya_finish_edit(e,false);
    assert(list()==initial && !pya_customized(s,e) && !pya_refresh(s,e));
    edit(4,0);
    assert(!pya_pick(other,e,0) && !pya_stage_candidate(other,e,0,1));
    auto expected=initial;
    std::rotate(expected.begin(),expected.begin()+4,expected.begin()+5);
    assert(list()==expected && pya_customized(s,e));
    edit(1,3);
    std::rotate(expected.begin()+1,expected.begin()+2,expected.begin()+4);
    assert(list()==expected);
    edit(2,PYA_HIDE);
    expected.erase(expected.begin()+2);
    assert(list()==expected);
    type("=");
    edit(1,0);
    std::swap(expected[5],expected[6]);
    assert(pya_offset(s)==5 && list()==expected);
    auto snapshot=std::string(pya_snapshot(e));
    assert(snapshot.find("PYA3 ")==0);
    pya_clear(e);
    assert(pya_restore(e,reinterpret_cast<const uint8_t*>(snapshot.data()),snapshot.size()));
    type("shi");
    assert(list()==expected && pya_pick(s,e,0) && std::string(pya_commit(s))==expected[0]);
    for (int n=0;n<3;++n) {
        type("shi");
        assert(list()==expected && pya_pick(s,e,2));
        pya_confirm(s,e,-1,n);
    }
    type("shi");
    assert(list()==expected);
    pya_enable(e,false);
    type("shi");
    assert(list()==initial && !pya_stage_candidate(s,e,0,1));
    pya_enable(e,true);
    pya_clear(e);
    type("shijianshijie");
    type(std::string(6,PYA_KEY_LEFT));
    edit(1,0);
    assert(pya_selection_length(s)==7 && pya_cursor(s)==7 && pya_pick(s,e,0));
    assert(std::string(pya_prefix(s))=="事件" && std::string(pya_raw(s))=="shijie");
    type(" ");
    assert(std::string(pya_commit(s))=="事件世界");
    type("shijian");
    edit(0,PYA_RESET_ORDER);
    assert(!pya_customized(s,e) && list().front()=="时间");
    pya_reset(s);
    type("emoji=");
    edit(4,1);
    edit(2,PYA_HIDE);
    auto moved=list();
    pya_reset(s);
    type("emoji");
    assert(list()==moved);
    pya_reset(s);
    type("api");
    assert(pya_pick(s,e,0) && std::string(pya_commit(s))=="API");
    assert(pya_stage_edit(e,PYA_ADD,"pr","Private Example"));
    pya_finish_edit(e,true);
    type("pr");
    assert(list().front()=="Private Example");
    edit(0,PYA_HIDE);
    assert(std::string(pya_snapshot(e)).find("Private Example")==std::string::npos);
    pya_clear(e);
    type("nihoa");
    assert(pya_suggested(s,0));
    edit(0,PYA_HIDE);
    for (auto& word:list()) assert(word!="你好");
    edit(0,PYA_RESET_ORDER);
    assert(pya_suggested(s,0) && pya_pick(s,e,0) && !pya_learnable(s));
    for (std::string bad:{"@shi\t是\t0\n@shi\t事\t0","@shi\t是\t-2","@shi\t是\t8192",
                          "@shi\t是\t-1\n@shi\t是\t-1","@./\t是\t1","@shi\t\t0"}) {
        auto bytes="PYA3 1 0\n"+bad+"\nEND 0\n";
        assert(!pya_restore(e,reinterpret_cast<const uint8_t*>(bytes.data()),bytes.size()));
    }
    pya_release(s);
    pya_release(other);
    pya_destroy(e);
    std::cout<<"Candidate moves, hides, reset, stale clients and mouse selection passed\n";
}
