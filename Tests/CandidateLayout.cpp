#include "../Mac/CandidateLayout.h"
#include <cassert>
#include <cstdio>
int main() {
    int count=0;
    for (int i=0;i<3;++i) {
        PYACandidateRect safe={-1440.0+i*1440,i==1?0.0:-900.0,1424,848};
        for (int x=0;x<1424;x+=11) for (int y=0;y<820;y+=9) for(int scale=1;scale<=2;++scale) {
            PYACandidateRect line={safe.x+x+.5,safe.y+y+.5,1,22};
            auto r=PYAPlaceCandidates(safe,line,380,408,scale);
            assert(r.x>=safe.x && r.x+r.width<=safe.x+safe.width);
            assert(r.y>=safe.y && r.y+r.height<=safe.y+safe.height);
            assert(r.y+r.height<=line.y-5 || r.y>=line.y+line.height+5);
            assert(r.width==408 && r.height==82);
            assert(PYAPlaceCandidates(safe,line,490,r.width,scale).width>=490);
            ++count;
        }
        auto fallback=PYAPlaceCandidates(safe,{NAN,0,1,0},2000,0,2);
        assert(fallback.x==safe.x && fallback.y==safe.y+64 && fallback.width==safe.width);
    }
    PYAPageGesture g{};
    assert(!PYAScrollPage(&g,10,1,1,1,0));
    assert(PYAScrollPage(&g,9,1.02,1,0,0)==1);
    assert(!PYAScrollPage(&g,90,1.03,1,0,0));
    assert(!PYAScrollPage(&g,90,1.5,1,0,1));
    assert(PYAScrollPage(&g,-25,2,1,1,0)==-1);
    assert(PYAScrollPage(&g,-1,3,0,0,0)==-1);
    assert(!PYAScrollPage(&g,-1,3.04,0,0,0));
    assert(PYAScrollPage(&g,1,3.2,0,0,0)==1);
    std::printf("%d candidate placements and paging gesture tests passed\n",count);
}
