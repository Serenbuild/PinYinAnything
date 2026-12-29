#pragma once
#include <algorithm>
#include <iostream>
#include <vector>
#include "../Core/Bridge.h"
#include "../Core/Personal.hpp"
#include <cassert>
#include <string>
inline void testBridge() {
    assert(!pya_create("missing-directory"));
    auto* e=pya_create("Data");
    auto *s=pya_session(), *other=pya_session();
    assert(e && s && other && pya_page_size(s)==5 && pya_limit()==128);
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
    type("shijian ");
    assert(pya_learnable(s) && !pya_confirm(s,e,-1,0) && !pya_size(e)); // Accepting the default stores nothing.
    type("shijian2");
    assert(std::string(pya_commit(s))=="事件" && pya_learnable(s));
    assert(pya_confirm(s,e,-1,1) && !pya_learnable(s));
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
        type(i?"1":"2");
        assert(!*pya_commit(s) && !pya_learnable(s));
        assert(std::string(pya_prefix(s))=="事件" && std::string(pya_raw(s))=="shijie");
        type(" ");
        assert(std::string(pya_commit(s))=="事件世界" && !*pya_prefix(s) && pya_learnable(s));
        // Learned only after the host took the whole text.
        assert(pya_confirm(s,e,-1,i));
        pya_reset(s);
    }
    assert(std::string(pya_snapshot(e))=="PYA1 1\nshijian\t事件\t4\nEND 1\n");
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
    type("k0");
    assert(std::string(pya_commit(s))=="k0" && !pya_learnable(s));
    pya_reset(s);
    type("nihoa ");
    assert(std::string(pya_commit(s))=="你好" && !pya_confirm(s,e,-1,2));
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
    // Choosing again moves that word to the front and keeps the rest arranged.
    type("shi");
    assert(list()==expected && pya_pick(s,e,2) && pya_confirm(s,e,-1,1));
    std::rotate(expected.begin(),expected.begin()+2,expected.begin()+3);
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
    assert(pya_suggested(s,0) && pya_pick(s,e,0) && !pya_confirm(s,e,-1,1));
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

// What the user chose last leads next time, however it was typed.
inline void testLearning() {
    auto e=pya_create("Data");
    auto s=pya_session();
    double time=0;
    auto type=[&](const std::string& keys) {
        pya_reset(s);
        for (auto key:keys) assert(pya_press(s,e,key));
    };
    auto first=[&](const std::string& keys) {
        type(keys);
        return std::string(pya_count(s)?pya_candidate(s,0):"");
    };
    auto choose=[&](const std::string& keys,const std::string& word) {
        type(keys);
        for (int i=0;i<pya_count(s);++i) if (word==pya_candidate(s,i)) {
            for (int page=0;page<i/5;++page) pya_press(s,e,'=');
            assert(pya_pick(s,e,i%5) && word==pya_commit(s));
            return pya_confirm(s,e,-1,time+=10);
        }
        assert(false);
        return false;
    };
    // One choice is enough, and one choice also corrects a mistake.
    assert(choose("shijian","实践") && first("shijian")=="实践");
    for (int i=0;i<20;++i) choose("shijian","事件");
    assert(choose("shijian","实践") && first("shijian")=="实践");
    choose("nihao","你浩");
    assert(first("nihao")=="你浩" && choose("nihao","你好") && first("nihao")=="你好");
    // Full pinyin, initials, a separator, completion and typos share a choice.
    pya_clear(e);
    choose("shijian","实践");
    assert(first("sj")=="实践" && first("shi'jian")=="实践");
    choose("sj","数据");
    assert(first("sj")=="数据" && first("shijian")=="实践" && first("shuju")=="数据");
    pya_clear(e);
    choose("shi'jian","事件");
    assert(first("shijian")=="事件");
    choose("shij","实践");
    assert(first("shij")=="实践" && !pya_suggested(s,0) && first("shijian")=="实践" && pya_count(s)>1);
    type("shij");
    assert(pya_count(s)>1); // Other completions stay available.
    choose("xi'an","系安");
    assert(first("xian")=="先");
    // A learned homophone does not take over sentences that need the usual word.
    pya_clear(e);
    choose("shijian","事件");
    assert(first("meiyoushijian")=="没有时间" && first("shijian")=="事件");
    // Long sentences keep the corrected version and survive a reload.
    const std::string long_="womenmingtianqugongyuan", fixed="我们明天取公园";
    choose(long_,fixed);
    assert(first(long_)==fixed);
    auto bytes=std::string(pya_snapshot(e));
    assert(bytes.find("PYA4 ")==0);
    pya_clear(e);
    assert(first(long_)!=fixed);
    assert(pya_restore(e,reinterpret_cast<const uint8_t*>(bytes.data()),bytes.size()) && first(long_)==fixed);
    auto older=bytes; older[3]='3';
    assert(!pya_restore(e,reinterpret_cast<const uint8_t*>(older.data()),older.size()));
    // Hand-arranged lists follow the latest choice, but a pin stays in front.
    pya_clear(e);
    type("shijian");
    assert(pya_stage_candidate(s,e,1,2));
    pya_finish_edit(e,true);
    choose("shijian","事件");
    assert(first("shijian")=="事件" && pya_customized(s,e));
    assert(pya_stage_edit(e,PYA_PIN,"shijian","事件"));
    pya_finish_edit(e,true);
    choose("shijian","实践");
    assert(first("shijian")=="事件");
    // Hidden, paused and switched-off states teach nothing.
    pya_clear(e);
    assert(pya_stage_edit(e,PYA_PAUSE,"",""));
    pya_finish_edit(e,true);
    assert(!choose("shijian","实践") && first("shijian")=="时间" && !pya_size(e));
    assert(pya_stage_edit(e,PYA_PAUSE,"",""));
    pya_finish_edit(e,true);
    // A single letter keeps its first character. Other choices come second.
    choose("w","玩");
    assert(first("w")=="我" && std::string(pya_candidate(s,1))=="玩");
    // Learning and moving other words never push a symbol off the page.
    for (auto word:{"友","右","油","游","优","尤"}) choose("you",word);
    assert(first("you")=="尤" && std::string(pya_candidate(s,4))=="→");
    // Picking characters one by one keeps the whole short word at once.
    pya_clear(e);
    auto spell=[&](const std::string& keys,const std::vector<std::string>& words,bool learns=true) {
        type(keys);
        std::string text;
        for (const auto& word:words) {
            int at=0;
            while (at<pya_count(s) && word!=pya_candidate(s,at)) ++at;
            assert(at<pya_count(s));
            for (int page=0;page<at/5;++page) pya_press(s,e,PYA_KEY_PAGE_DOWN);
            assert(pya_press(s,e,char('1'+at%5)));
            text+=word;
            assert(*pya_commit(s) ? text==pya_commit(s) : text==pya_prefix(s));
        }
        assert(*pya_commit(s) && pya_confirm(s,e,-1,time+=10)==learns);
    };
    assert(first("chenmushi")!="陈慕诗");
    spell("chenmushi",{"陈","慕","诗"});
    assert(first("chenmushi")=="陈慕诗" && first("chenmush")=="陈慕诗");
    // A separated spelling must not change the plain syllable xian.
    const auto usual=first("xian");
    spell("xi'an",{"西","安"},false);
    assert(first("xian")==usual);
    // Taking the first word of a sentence by its default teaches nothing.
    pya_clear(e);
    type("womenjintianqubeijing");
    int front=0;
    while (std::string(pya_candidate(s,front))!="我们") ++front;
    assert(front<5 && pya_partial(s,front) && !pya_partial(s,0));
    assert(pya_press(s,e,char('1'+front)) && std::string(pya_raw(s))=="jintianqubeijing");
    assert(pya_press(s,e,' ') && std::string(pya_commit(s))=="我们今天去北京");
    assert(!pya_confirm(s,e,-1,time+=10) && !pya_size(e));
    // Hiding a front word applies to its own spelling. It cannot be reordered.
    type("womenjintianqubeijing");
    assert(!pya_stage_candidate(s,e,front,0) && !pya_stage_candidate(s,e,0,front));
    assert(pya_stage_candidate(s,e,front,PYA_HIDE));
    pya_finish_edit(e,true);
    assert(pya_refresh(s,e));
    for (int i=0;i<pya_count(s);++i) assert(std::string(pya_candidate(s,i))!="我们");
    assert(first("women")!="我们");
    assert(!pya_stage_edit(e,PYA_RELEASE,"women","他们") && pya_stage_edit(e,PYA_RELEASE,"women","我们"));
    pya_finish_edit(e,true);
    assert(first("women")=="我们" && std::string(pya_snapshot(e))=="PYA1 1\nEND 0\n");
    // A wider page selects with its own digits. Highlighting moves across pages.
    pya_set_page(e,9);
    type("shi");
    const std::string seventh=pya_candidate(s,6);
    assert(pya_page_size(s)==9 && pya_press(s,e,'7') && seventh==pya_commit(s));
    pya_set_page(e,99);
    type("shi=");
    assert(pya_offset(s)==9);
    pya_set_page(e,5);
    type("shi\t\t");
    const std::string third=pya_candidate(s,2);
    assert(pya_focus(s)==2 && pya_press(s,e,' ') && third==pya_commit(s));
    assert(pya_confirm(s,e,-1,time+=10) && first("shi")==third);
    type("shi\t\t\t\t\t");
    assert(pya_offset(s)==5 && !pya_focus(s) && pya_press(s,e,PYA_KEY_PREVIOUS));
    assert(!pya_offset(s) && pya_focus(s)==4 && pya_press(s,e,'=') && !pya_focus(s));
    // ASCII punctuation is a choice. Quotes alternate until the client changes.
    auto sign=[&](char c) { return pya_press(s,e,c) ? std::string(pya_commit(s)) : std::string(1,c); };
    pya_restart(s);
    assert(sign('"')=="“" && sign('"')=="”" && sign('"')=="“");
    pya_reset(s);
    assert(sign('"')=="”" && sign('"')=="“" && !pya_press(s,e,'\b') && sign('"')=="“");
    pya_restart(s);
    assert(sign('"')=="“" && !pya_press(s,e,'\r') && sign('"')=="“");
    pya_set_plain(e,true);
    assert(sign(',')=="," && sign('"')=="\"" && sign('<')=="<");
    for (char c:std::string("nihao")) pya_press(s,e,c);
    assert(sign(',')=="你好,");
    pya_set_plain(e,false);
    // The sentence budget is bounded and the whole store still round-trips.
    pya::Personal many;
    for (int i=0;i<200;++i) {
        std::string key(20,'a');
        key[0]+=i%26; key[1]+=i/26;
        assert(many.note(key,"甲乙丙丁戊己庚"));
    }
    pya::Personal copy;
    assert(many.size()==pya::Personal::sentenceLimit && copy.restore(many.snapshot()));
    pya_release(s);
    pya_destroy(e);
    std::cout<<"Recency, corrections, abbreviations, sentences and arranged lists passed\n";
}
