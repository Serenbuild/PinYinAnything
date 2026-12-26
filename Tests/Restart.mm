// Separate fixture executable. Never invoke the user's application-support path.
#import "../Mac/Store.hpp"
#include "../Core/Engine.hpp"
#include <sys/stat.h>
#include <cstring>

int main(int argc,const char *argv[]) {
    @autoreleasepool {
        if (argc!=2) return 1;
        umask(0077);
        NSString *dir=NSFileManager.defaultManager.currentDirectoryPath;
        NSURL *file=[NSURL fileURLWithPath:[dir stringByAppendingPathComponent:@"fixture.v1"]];
        pya::Personal preferences;
        pya::Lexicon lex("Data");
        if (!local::load(file,preferences)) return 2;
        auto first=lex.lookup("shijian",&preferences).at(0);
        if (!strcmp(argv[1],"learn")) {
            if (first!="时间" || preferences.size()) return 3;
            pya::Fragment last;
            for (int i=0; i<2; ++i) {
                pya::Session session;
                for (char c:std::string("shijian")) session.key(c,lex,&preferences);
                auto result=session.key('2',lex,&preferences);
                if (result.commit!="事件") return 4;
                preferences.confirm("shijian",result.commit,last,SIZE_MAX,i);
            }
            return local::save(file,local::encode(preferences)) ? 0 : 5;
        }
        if (!strcmp(argv[1],"reload")) {
            if (first!="事件" || preferences.size()!=1) return 6;
            preferences.clear();
            return local::save(file,local::encode(preferences)) ? 0 : 7;
        }
        if (!strcmp(argv[1],"cleared"))
            return first=="时间" && preferences.size()==0 ? 0 : 8;
        return 9;
    }
}
