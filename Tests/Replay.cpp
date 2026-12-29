// Synthetic, dictionary-only replay. Run the same inputs against both builds.
#include "Core/Engine.hpp"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>
#include <random>

int main(int argc,char** argv) {
    pya::Lexicon lex("Data");
    std::mt19937 gen(31415);
    std::vector<std::string> inputs;
    for (auto file:{"words","technical","everyday"}) {
        std::ifstream stream(std::string("Data/")+file+".tsv");
        int weight;
        std::string k,t;
        while (stream>>k>>t>>weight) {
            k.erase(std::remove(k.begin(),k.end(),'\''),k.end());
            if (k.size()<4) continue;
            inputs.push_back(k);
            auto a=k;
            auto i=gen()%(k.size()-1);
            std::swap(a[i],a[i+1]);
            inputs.push_back(a);
            a=k;
            a.erase(gen()%a.size(),1);
            inputs.push_back(a);
            a=k;
            a.insert(gen()%a.size(),1,'a'+gen()%26);
            inputs.push_back(a);
            a=k;
            a[gen()%a.size()]='a'+gen()%26;
            inputs.push_back(a);
        }
        if (!stream.eof()) return 1;
    }
    if (argc==2 && std::string(argv[1])=="--dump") {
        for (bool fuzzy:{false,true}) {
            lex.setFuzzy(fuzzy);
            for (const auto& key:inputs) {
                pya::Hints hints;
                for (const auto& w:lex.lookup(key,nullptr,&hints)) std::cout<<w<<'\t';
                std::cout<<"|";
                for (const auto& h:hints.suggested) std::cout<<h<<'\t';
                std::cout<<'\n';
            }
        }
        return 0;
    }
    using namespace std::chrono;
    for (int round=0;round<4;++round) {
        std::vector<double> samples;
        for (int i=0;i<500;++i) {
            const auto& key=inputs[i*53%inputs.size()];
            pya::Session session;
            for (char c:key) {
                auto t=steady_clock::now();
                session.key(c,lex);
                samples.push_back(duration<double,std::micro>(steady_clock::now()-t).count());
            }
        }
        std::sort(samples.begin(),samples.end());
        std::cout<<samples.size()<<" keys, microseconds per key: p50 "<<samples[samples.size()/2]
                 <<" p95 "<<samples[samples.size()*95/100]<<" p99 "<<samples[samples.size()*99/100]<<"\n";
    }
}
