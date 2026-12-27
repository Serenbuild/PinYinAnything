#pragma once
#include "../Core/Bridge.h"
#include <cassert>
#include <string>
inline void testBridge() {
    assert(!pya_create("missing-directory"));
    auto* e=pya_create("Data");
    auto *s=pya_session(), *other=pya_session();
    assert(e && s && other && pya_page_size()==5 && pya_limit()==64);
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
        assert(std::string(pya_commit(s))=="事件" && std::string(pya_raw(s))=="shijie");
        assert(pya_confirm(s,e,-1,i)==(i==1));
        type(" ");
        assert(std::string(pya_commit(s))=="世界");
        pya_reset(s);
    }
    assert(std::string(pya_snapshot(e))=="PYA1 1\nshijian\t事件\t2\nEND 1\n");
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
