#include "trie.hpp"
#include "radix_tree.hpp"
#include <algorithm>
#include <iostream>
#include <map>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

using namespace ta6404;
static void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}
static void compare(Index& index, const std::map<std::string,std::int64_t>& oracle, const std::string& prefix) {
    std::vector<std::string> keys;
    std::vector<WeightedKey> ranked;
    for (const auto& item : oracle) if (item.first.compare(0,prefix.size(),prefix)==0) {
        keys.push_back(item.first); ranked.push_back(item);
    }
    std::sort(ranked.begin(),ranked.end(),[](const auto& a,const auto& b){
        return a.second!=b.second ? a.second>b.second : a.first<b.first;
    });
    require(index.enumerate(prefix)==keys,"enumeration differs from oracle");
    require(index.prefix_exists(prefix)==!keys.empty(),"prefix differs from oracle");
    require(index.top_k(prefix,0).empty(),"k=0");
    require(index.top_k(prefix,10000)==ranked,"k larger than candidate count");
    if (ranked.size()>5) ranked.resize(5);
    require(index.top_k(prefix,5)==ranked,"top-k differs from oracle");
}
int main() {
    try {
        StandardTrie trie;
        RadixTree radix;
        std::map<std::string,std::int64_t> oracle;
        std::mt19937 rng(7319);
        for (int i=0;i<3000;++i) {
            std::string key;
            const auto length=1+rng()%7;
            for (unsigned j=0;j<length;++j) key+=static_cast<char>('a'+rng()%4);
            if (rng()%2) {
                const std::int64_t weight=1+rng()%23;
                const bool fresh=oracle.count(key)==0;
                oracle[key]=weight;
                require(trie.insert(key,weight)==fresh && radix.insert(key,weight)==fresh,"insert/update result");
            } else {
                const bool erased=oracle.erase(key)!=0;
                require(trie.erase(key)==erased && radix.erase(key)==erased,"erase result");
            }
            require(trie.validate_invariants() && radix.validate_invariants(),"mutation invariant");
            require(trie.size()==oracle.size() && radix.size()==oracle.size(),"size");
            require(trie.contains(key)==(oracle.count(key)>0) && radix.contains(key)==(oracle.count(key)>0),"exact membership");
            if (i%25==0) {
                const auto prefix=key.substr(0,rng()%(key.size()+1));
                compare(trie,oracle,prefix); compare(radix,oracle,prefix);
            }
        }
        for (Index* index : std::vector<Index*>{&trie,&radix}) {
            compare(*index,oracle,"");
            compare(*index,oracle,"z");
            for (const std::string bad : {"\x80","\xC0\xAF","\xE2\x82","\xED\xA0\x80","\xF4\x90\x80\x80"}) {
                auto rejects=[&](auto f) { try { f(); } catch (const std::invalid_argument&) { return; } throw std::runtime_error("invalid UTF-8 accepted"); };
                rejects([&]{index->insert(bad);}); rejects([&]{index->contains(bad);});
                rejects([&]{index->erase(bad);}); rejects([&]{index->prefix_exists(bad);});
                rejects([&]{index->enumerate(bad);}); rejects([&]{index->longest_prefix_match(bad);});
            }
            require(index->size()==oracle.size(),"invalid input mutated index");
            const std::string long_key(1000,'x');
            require(index->insert(long_key) && index->contains(long_key),"1000-symbol key");
            require(index->enumerate("x")==std::vector<std::string>{long_key},"long key recursive enumeration");
            require(index->erase(long_key) && !index->contains(long_key),"long key erase");
            for (const auto& item:oracle) require(index->erase(item.first),"erase all");
            require(index->size()==0 && index->enumerate("").empty() && index->top_k("",20).empty(),"empty after erase");
        }
        require(trie.validate_invariants() && radix.validate_invariants(),"empty invariants");
        std::cout<<"STRUCTURE PASS: 3000 randomized mutations, ranking oracle, malformed UTF-8 and 1000-symbol key.\n";
        return 0;
    } catch (const std::exception& e) { std::cerr<<"STRUCTURE FAIL: "<<e.what()<<'\n'; return 1; }
}
