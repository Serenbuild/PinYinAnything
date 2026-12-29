// Random keys, damaged dictionaries and damaged packs, checked against rules
// that must always hold. Run several seeds with sanitizers: make fuzz
#include "../Core/Bridge.h"
#include "../Core/Pack.hpp"
#include "../Core/Engine.hpp"
#include "Cell.hpp"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <random>
#include <string>
#include <unistd.h>
#include <utility>

namespace {
long edits=0; // Dictionary edits. They retire what other sessions had open.
std::string trail; // Synthetic keys since the last reset, printed on failure.
#define CHECK(rule) do { if (!(rule)) { std::cerr<<"Broken rule at line "<<__LINE__<<": " #rule "\nKeys:"; \
    for (unsigned char c:trail) std::cerr<<' '<<(c>32 && c<127 ? std::string(1,char(c)) : "#"+std::to_string(c)); \
    std::cerr<<'\n'; std::abort(); } } while (0)

bool utf8(const std::string& s) {
    for (std::size_t i=0;i<s.size();) {
        const auto c=static_cast<unsigned char>(s[i]);
        const int n=c<0x80?1:c>=0xc2&&c<0xe0?2:c>=0xe0&&c<0xf0?3:c>=0xf0&&c<0xf5?4:0;
        if (!n || i+n>s.size()) return false;
        for (int j=1;j<n;++j) if ((static_cast<unsigned char>(s[i+j])&0xc0)!=0x80) return false;
        i+=n;
    }
    return true;
}

struct Keyboard {
    PYAEngine* e;
    PYASession* s=pya_session();
    std::mt19937& gen;
    double time=0;
    long seen=0;
    Keyboard(PYAEngine* engine,std::mt19937& g):e(engine),gen(g) {}
    ~Keyboard() { pya_release(s); }
    std::string raw() const { return pya_raw(s); }
    std::string prefix() const { return pya_prefix(s); }
    unsigned roll(unsigned n) { return gen()%n; }

    void state() {
        const int count=pya_count(s), offset=pya_offset(s), width=pya_page_size(s);
        CHECK(width>=5 && width<=9 && offset%width==0 && (!offset || offset<count));
        CHECK(!count || offset+pya_focus(s)<count);
        CHECK(pya_cursor(s)<=int(raw().size()) && pya_selection_length(s)<=int(raw().size()));
        CHECK(int(raw().size())<=pya_limit());
        CHECK(!raw().empty() || (!count && prefix().empty()));
        CHECK(utf8(prefix()) && utf8(pya_commit(s)));
        for (int i=offset;i<std::min(count,offset+width);++i) {
            const char* text=pya_candidate(s,i);
            CHECK(text && *text && utf8(text));
        }
        CHECK(!pya_candidate(s,count) && !pya_candidate(s,-1));
    }
    void press(unsigned char key) {
        // Stale candidates are never submitted, so the next key starts afresh.
        if (std::exchange(seen,edits)!=edits) { pya_reset(s); trail+='|'; }
        const auto before=raw(), chosen=prefix();
        const bool full=pya_at_limit(s);
        trail+=char(key);
        const bool handled=pya_press(s,e,key);
        const std::string out=pya_commit(s);
        state();
        if (before.empty()) return;
        // While a composition is open, no key may reach the document as well.
        CHECK(handled);
        if (key>='a' && key<='z') {
            CHECK(out.empty() && prefix()==chosen && raw().size()==before.size()+(full?0:1));
        } else if (key==PYA_KEY_LEFT || key==PYA_KEY_RIGHT || key==PYA_KEY_HOME || key==PYA_KEY_END ||
                   key==PYA_KEY_PAGE_UP || key==PYA_KEY_PAGE_DOWN || key==PYA_KEY_NEXT || key==PYA_KEY_PREVIOUS) {
            CHECK(out.empty() && raw()==before && prefix()==chosen);
        } else if (key=='\b' || key==PYA_KEY_DELETE) {
            // One letter at a time, or a chosen part turned back into letters.
            CHECK(out.empty() && (raw().size()+1>=before.size()));
        } else if (key=='\r') CHECK(out==chosen+before && raw().empty());
        else if (key==27) CHECK(out.empty() && raw().empty());
        else if (raw().empty()) CHECK(out.compare(0,chosen.size(),chosen)==0 && out.size()>chosen.size());
        else CHECK(out.empty());
    }
    void act() {
        static const std::string keys="aaaeeiioouunnnggghhhzzsscxydbtwmjqlkfprv";
        static const std::string marks=" 12345678901'-=,.?!:;()\\/\"<>[]^_$~@#%&*+|{}`AZ";
        static const char moves[]={PYA_KEY_LEFT,PYA_KEY_RIGHT,PYA_KEY_HOME,PYA_KEY_END,PYA_KEY_DELETE,'\b','\b',
            PYA_KEY_PAGE_UP,PYA_KEY_PAGE_DOWN,PYA_KEY_PAGE_DOWN,PYA_KEY_NEXT,PYA_KEY_PREVIOUS,'\r',27};
        const auto kind=roll(100);
        if (kind<62) press(keys[roll(keys.size())]);
        else if (kind<76) press(marks[roll(marks.size())]);
        else if (kind<90) press(moves[roll(sizeof moves)]);
        else if (kind<92) press(static_cast<unsigned char>(32+roll(95)));
        else if (kind<95) {
            const auto before=raw();
            const int index=int(roll(10));
            const bool valid=seen==edits && !before.empty() && index<pya_page_size(s) && pya_offset(s)+index<pya_count(s);
            CHECK(pya_pick(s,e,index)==valid);
            CHECK(!valid || raw().size()<before.size());
            state();
        } else if (kind<98) {
            if (pya_stage_candidate(s,e,int(roll(10))-1,int(roll(12))-3)) {
                const bool commit=roll(4);
                pya_finish_edit(e,commit);
                if (commit) seen=++edits;
                CHECK(pya_refresh(s,e)==commit);
                state();
            }
        } else if (kind==98) {
            pya_set_page(e,int(roll(12)));
            pya_set_plain(e,roll(2));
            pya_set_fuzzy(e,roll(2));
            pya_set_keys(e,roll(2),int(roll(3)));
        } else {
            if (roll(2)) pya_restart(s); else pya_reset(s);
            trail.clear();
            CHECK(raw().empty() && prefix().empty());
        }
        if (*pya_commit(s) && pya_learnable(s) && roll(4)) pya_confirm(s,e,roll(2) ? -1 : int(roll(50)),time+=roll(6));
        if (raw().empty()) trail.clear();
    }
};
// What was saved can always be loaded again, unchanged.
std::string saved(PYAEngine* e) {
    const std::string bytes=pya_snapshot(e);
    pya::Personal copy;
    CHECK(copy.restore(bytes) && copy.snapshot()==bytes);
    return bytes;
}
void damage(std::string& bytes,std::mt19937& gen,bool text) {
    for (auto edits=1+gen()%4;edits--;) {
        if (bytes.empty()) return;
        const auto at=gen()%bytes.size();
        switch (gen()%5) {
            case 0: bytes[at]=char(gen()); break;
            case 1: bytes[at]=char(bytes[at]^(1<<gen()%8)); break;
            case 2: if (text) bytes.erase(at,1+gen()%8); else bytes[at]=char(0xff); break;
            case 3: if (text) bytes.insert(at,bytes.substr(gen()%bytes.size(),gen()%40)); else bytes[at]=0; break;
            case 4: if (gen()%8==0) bytes.resize(at); break;
        }
    }
}
}

int main(int argc,char** argv) {
    const unsigned seed=argc>1 ? unsigned(std::atoi(argv[1])) : 1;
    const double seconds=argc>2 ? std::atof(argv[2]) : 10;
    std::mt19937 gen(seed);
    using clock=std::chrono::steady_clock;
    const auto start=clock::now();
    auto spent=[&]() { return std::chrono::duration<double>(clock::now()-start).count(); };

    // The mapped file and the text files must be the same dictionary.
    char folder[]="/tmp/pya-fuzz-XXXXXX";
    if (!mkdtemp(folder)) return 2;
    const std::string dir=folder;
    const std::string bytes=pya::Pack::build("Data");
    auto store=[&](const std::string& data) {
        std::ofstream(dir+"/lexicon.pack",std::ios::binary).write(data.data(),std::streamsize(data.size()));
    };
    for (auto name:{"extras","symbols","context","common"})
        std::ofstream(dir+"/"+name+".tsv")<<std::ifstream(std::string("Data/")+name+".tsv").rdbuf();
    store(bytes);
    long presses=0, restored=0, accepted=0, packs=0, refused=0;
    {
        auto* e=pya_create(folder);
        CHECK(e);
        pya::Lexicon lex("Data");
        Keyboard one(e,gen), two(e,gen);
        const std::string scel=cellFile("测试词库",{{"mo'ni","模拟"},{"ce'shi'ci","测试词"},{"nv'xia","女侠"}});
        long broken=0, kept=0;
        while (spent()<seconds*0.6) {
            // Imported lists come from the web and are never trusted.
            for (int i=0;i<20;++i) {
                auto bad=scel;
                if (i) damage(bad,gen,gen()%2);
                const char* out=pya_stage_cells(e,reinterpret_cast<const uint8_t*>(bad.data()),bad.size(),nullptr);
                ++broken;
                if (!out) { CHECK(i); continue; }
                ++kept;
                std::string text=out;
                pya::Cells cells;
                CHECK(utf8(text) && cells.restore(text,lex.pack()) && cells.store()==text);
                const bool commit=gen()%8==0 && pya_cell_lists(e)<5;
                pya_finish_cells(e,commit);
                if (commit) ++edits;
                damage(text,gen,true);
                if (cells.restore(text,lex.pack())) CHECK(cells.size()<=pya::Cells::capacity);
            }
            for (int i=0;i<400;++i,++presses) (gen()%5 ? one : two).act();
            const auto snapshot=saved(e);
            // A damaged backup is refused, or is itself a complete valid one.
            for (int i=0;i<20;++i,++restored) {
                auto bad=snapshot;
                damage(bad,gen,true);
                pya::Personal copy;
                if (!copy.restore(bad)) continue;
                ++accepted;
                CHECK(copy.snapshot()==bad);
                lex.lookup("shijian",&copy);
            }
        }
        std::cout<<"Seed "<<seed<<": "<<broken<<" damaged word lists ("<<kept<<" usable)\n";
        pya_destroy(e);
    }
    while (spent()<seconds) {
        auto bad=bytes;
        damage(bad,gen,false);
        // Headers and index tables sit apart from the bulk of the words.
        if (gen()%2) bad[gen()%120]=char(gen());
        store(bad);
        ++packs;
        if (auto* e=pya_create(folder)) {
            Keyboard keys(e,gen);
            for (char c:std::string("womenshijian")) pya_press(keys.s,e,static_cast<unsigned char>(c));
            pya_destroy(e);
        } else ++refused;
    }
    for (auto name:{"lexicon.pack","extras.tsv","symbols.tsv","context.tsv","common.tsv"}) std::remove((dir+"/"+name).c_str());
    rmdir(folder);
    std::cout<<"Seed "<<seed<<": "<<presses<<" actions, "<<restored<<" damaged dictionaries ("<<accepted
             <<" still valid), "<<packs<<" damaged packs ("<<refused<<" refused)\n";
}
