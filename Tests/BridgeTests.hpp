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
    pya_release(s);
    pya_release(other);
    pya_destroy(e);
}
