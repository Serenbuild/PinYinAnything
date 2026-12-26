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
    for (auto raw:{"3.14","127.0.0.1:8080","10:30","v0.3.0","v2","gpt4","gpt-4",
                  "github.com","github.com/org/test?a=1&b=2","https://example.org:8080/a?q=2",
                  "user@example.com","localhost:8080","Qwen3.8","zzzz ","zzzz!","nihao9",
                  "zzzz4","nihao/","nihaoA","v0.4.0 "}) check(raw,raw);
    check(std::string(90,'q'),std::string(90,'q'));
    check("nihao.","你好。");
    check("nihao,shijie!","你好，世界！");
    check("nihao1","你好");
    check("weixiao2","😊");
    check("ai2","AI");
    check("api ","API");
    check("github.com nihao ","github.com 你好");
    check("3.14,nihao ","3.14，你好");
    check("2026nian ","2026年");
    check("github.com,nihao ","github.com，你好");
    pya::Session a,b;
    for (char c:std::string("github.")) a.key(c,lex);
    assert(b.key('.',lex).commit=="。");
    a.clear();
    assert(a.key('.',lex).commit=="。");
    std::cout<<"Literal, numeric, punctuation and shortcut checks passed\n";
}
