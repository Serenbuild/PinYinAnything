#include "Modes.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace pya {
namespace {
bool numeric(char c) { return c>='0' && c<='9'; }
const char* const plain[]={"零","一","二","三","四","五","六","七","八","九"};
const char* const formal[]={"零","壹","贰","叁","肆","伍","陆","柒","捌","玖"};
const char* const days[]={"日","一","二","三","四","五","六"};

// Up to sixteen digits without leading zeros.
std::string chinese(const std::string& digits,bool capital) {
    static const char* const small[2][4]={{"","十","百","千"},{"","拾","佰","仟"}};
    static const char* const large[]={"","万","亿","万亿"};
    const auto* names=capital ? formal : plain;
    std::string out;
    bool zero=false;
    const auto n=digits.size();
    for (std::size_t i=0;i<n;++i) {
        const auto place=n-1-i;
        const int d=digits[i]-'0';
        if (d) {
            if (zero) out+=names[0];
            zero=false;
            // 十二 rather than 一十二, but 壹拾贰 on cheques.
            if (capital || d!=1 || place%4!=1 || !out.empty()) out+=names[d];
            out+=small[capital][place%4];
        } else zero=!out.empty();
        if (place%4==0) {
            const auto from=i>=3 ? i-3 : 0;
            if (digits.substr(from,i-from+1).find_first_not_of('0')!=std::string::npos) out+=large[place/4];
        }
    }
    // 万亿 is written once when both of its groups are present.
    if (n>12) if (auto at=out.find("万亿"); at!=std::string::npos && n>12) {
        const auto lower=digits.substr(n-12,4);
        if (lower.find_first_not_of('0')!=std::string::npos) out.erase(at+3,3);
    }
    return out.empty() ? names[0] : out;
}
std::string grouped(const std::string& digits) {
    std::string out;
    for (std::size_t i=0;i<digits.size();++i) {
        if (i && (digits.size()-i)%3==0) out+=',';
        out+=digits[i];
    }
    return out;
}
std::string money(const std::string& whole,std::string cents) {
    cents.resize(2,'0');
    const int tens=cents[0]-'0', ones=cents[1]-'0';
    std::string out=whole=="0" && (tens || ones) ? "" : chinese(whole,true)+"元";
    if (!tens && !ones) return out+"整";
    if (tens) out+=std::string(formal[tens])+"角";
    else if (!out.empty()) out+=formal[0];
    return ones ? out+formal[ones]+"分" : out+"整";
}
int length(int year,int month) {
    static const int days[]={31,28,31,30,31,30,31,31,30,31,30,31};
    return month==2 && (year%4==0 && (year%100 || year%400==0)) ? 29 : days[month-1];
}
std::string two(int n) { return (n<10 ? "0" : "")+std::to_string(n); }

struct Sum {
    const std::string& text;
    std::size_t at=0;
    int depth=0, steps=0;
    bool ok=true;
    double primary() {
        if (at<text.size() && text[at]=='-' && depth<32) {
            ++at; ++depth;
            const auto value=-primary();
            --depth;
            return value;
        }
        if (at<text.size() && text[at]=='(' && depth<32) {
            ++at; ++depth;
            const auto value=sum();
            --depth;
            if (at>=text.size() || text[at]!=')') { ok=false; return 0; }
            ++at;
            return percent(value);
        }
        const auto start=at;
        int points=0;
        while (at<text.size() && (numeric(text[at]) || text[at]=='.')) points+=text[at++]=='.';
        if (at==start || points>1 || at-start>18 || text[at-1]=='.' || text[start]=='.') { ok=false; return 0; }
        return percent(std::strtod(text.substr(start,at-start).c_str(),nullptr));
    }
    double percent(double value) {
        while (at<text.size() && text[at]=='%') { ++at; value/=100; ++steps; }
        return value;
    }
    double product() {
        auto value=primary();
        while (ok && at<text.size() && (text[at]=='*' || text[at]=='/')) {
            const char sign=text[at++];
            const auto next=primary();
            ++steps;
            if (sign=='/' && next==0) ok=false;
            else value=sign=='*' ? value*next : value/next;
        }
        return value;
    }
    double sum() {
        auto value=product();
        while (ok && at<text.size() && (text[at]=='+' || text[at]=='-')) {
            const char sign=text[at++];
            const auto next=product();
            ++steps;
            value+=sign=='+' ? next : -next;
        }
        return value;
    }
};
std::vector<std::string> date(const std::string& typed) {
    int part[3]={};
    std::size_t at=0;
    char mark=0;
    for (int i=0;i<3;++i) {
        const auto start=at;
        while (at<typed.size() && numeric(typed[at]) && at-start<4) part[i]=part[i]*10+(typed[at++]-'0');
        if (at==start || (i==0 && at-start!=4) || (i && at-start>2)) return {};
        if (i==2) break;
        if (at>=typed.size() || (typed[at]!='.' && typed[at]!='-' && typed[at]!='/') || (mark && typed[at]!=mark)) return {};
        mark=typed[at++];
    }
    const auto [year,month,day]=part;
    if (at!=typed.size() || year<1000 || month<1 || month>12 || day<1 || day>length(year,month)) return {};
    // Sakamoto's method.
    static const int shift[]={0,3,2,5,0,3,5,1,4,6,2,4};
    const int y=month<3 ? year-1 : year;
    const int week=(y+y/4-y/100+y/400+shift[month-1]+day)%7;
    std::string digits;
    for (char c:std::to_string(year)) digits+=c=='0' ? "〇" : plain[c-'0'];
    return {std::to_string(year)+"年"+std::to_string(month)+"月"+std::to_string(day)+"日",
            std::to_string(year)+"-"+two(month)+"-"+two(day),
            digits+"年"+chinese(std::to_string(month),false)+"月"+chinese(std::to_string(day),false)+"日",
            std::string("星期")+days[week]};
}
}

std::vector<std::string> moment(const std::string& key,const std::tm& now) {
    const auto year=std::to_string(now.tm_year+1900);
    const auto day=year+"-"+two(now.tm_mon+1)+"-"+two(now.tm_mday);
    const auto time=two(now.tm_hour)+":"+two(now.tm_min);
    if (key=="rq") return {year+"年"+std::to_string(now.tm_mon+1)+"月"+std::to_string(now.tm_mday)+"日",day};
    if (key=="sj") return {time,day+" "+time};
    if (key=="xq" && now.tm_wday>=0 && now.tm_wday<7)
        return {std::string("星期")+days[now.tm_wday],std::string("周")+days[now.tm_wday]};
    return {};
}
bool version(const std::string& raw) {
    if (raw.size()<2 || raw[0]!='v' || !numeric(raw[1]) || raw.back()=='.') return false;
    std::size_t points=0;
    for (std::size_t i=1;i<raw.size();++i) {
        if (raw[i]=='.') { if (raw[i-1]=='.') return false; ++points; }
        else if (!numeric(raw[i])) return false;
    }
    const auto first=std::min(raw.find('.'),raw.size())-1;
    return first<=2 && (points || raw.size()<=3);
}
std::vector<std::string> figure(const std::string& typed) {
    std::vector<std::string> out;
    const auto known=[](char c) { return numeric(c) || std::string("+-*/().%").find(c)!=std::string::npos; };
    if (typed.empty() || typed.size()>64 || !std::all_of(typed.begin(),typed.end(),known)) return out;
    if (version("v"+typed)) out.push_back("v"+typed);
    for (auto& text:date(typed)) out.push_back(std::move(text));
    const auto point=typed.find('.');
    auto whole=typed.substr(0,point);
    const auto part=point==std::string::npos ? std::string() : typed.substr(point+1);
    if (std::all_of(whole.begin(),whole.end(),numeric) && std::all_of(part.begin(),part.end(),numeric) &&
        !whole.empty() && (point==std::string::npos || !part.empty())) {
        whole.erase(0,std::min(whole.find_first_not_of('0'),whole.size()-1));
        if (whole.size()>16) return out;
        auto read=chinese(whole,false);
        if (!part.empty()) { read+="点"; for (char c:part) read+=plain[c-'0']; }
        out.push_back(read);
        if (part.size()<=2) out.push_back(money(whole,part));
        if (part.empty()) out.push_back(chinese(whole,true));
        if (whole.size()>3) out.push_back(grouped(whole)+(part.empty() ? "" : "."+part));
        return out;
    }
    Sum sum{typed};
    const auto value=sum.sum();
    if (!sum.ok || sum.at!=typed.size() || !sum.steps || !std::isfinite(value) || std::fabs(value)>=1e15) return out;
    char text[64];
    std::snprintf(text,sizeof text,"%.8f",value);
    std::string result=text;
    result.erase(result.find_last_not_of('0')+1);
    if (result.back()=='.') result.pop_back();
    if (result=="-0") result="0";
    out.push_back(result);
    out.push_back(typed+"="+result);
    return out;
}
}
