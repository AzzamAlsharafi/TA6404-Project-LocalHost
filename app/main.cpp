#include "trie.hpp"
#include "radix_tree.hpp"
#include "experiment_internal.hpp"
#include "real_data_internal.hpp"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <vector>

using namespace ta6404;
namespace ex = ta6404::experiment;
namespace rd = ta6404::real_data;
namespace fs = std::filesystem;
struct EndOfInput {};

static std::string input(const std::string& prompt) {
    std::cout<<prompt<<std::flush;
    std::string s;
    if(!std::getline(std::cin,s)) throw EndOfInput{};
    if(!s.empty() && s.back()=='\r')s.pop_back();
    return s;
}
static int number(const std::string& prompt,int lo,int hi,int def=-1){
    for(;;){
        auto s=input(prompt); if(s.empty()&&def>=lo&&def<=hi)return def;
        std::istringstream in(s); int n; char extra;
        if(in>>n && !(in>>extra) && n>=lo && n<=hi)return n;
        std::cout<<"Enter an integer from "<<lo<<" to "<<hi<<".\n";
    }
}
static void title(const std::string& s){
    std::cout<<"\n============================================================\n"<<s<<"\n============================================================\n";
}
static void check(bool condition,const std::string& message){if(!condition)throw std::runtime_error(message);}
static std::string label(const std::string& name){return name=="trie"?"Standard Trie":"Radix Tree";}
static std::string key_input(bool empty){
    for(;;){
        auto s=input(empty?"Prefix (empty = all): ":"Key: ");
        try{auto n=decode_utf8(s).size();if((empty||n>0)&&n<=128&&s.find('\t')==std::string::npos)return s;}
        catch(const std::invalid_argument&){}
        std::cout<<"Use valid UTF-8 text, at most 128 symbols, without tabs.\n";
    }
}
static fs::path output_dir(const std::string& name){
    fs::create_directories("output");
    for (unsigned i=1;;++i) {
        const auto p=fs::path("output")/(name+"_"+std::to_string(i));
        if (fs::create_directory(p)) {
            fs::create_directory(p/"results");
            return p;
        }
    }
}
static void counts(const OperationStats& s){
    std::cout<<"  Symbol attempts: "<<s.character_comparisons
             <<" | Node/edge visits: "<<s.node_visits<<" | Sibling scans: "<<s.sibling_inspections
             <<"\n  Edge splits: "<<s.edge_splits<<" | Edge merges: "<<s.edge_merges<<"\n";
}
static void metrics(const Index& x){
    std::cout<<"  Keys: "<<x.size()<<" | Nodes (excluding root): "<<x.node_count()
             <<"\n  Logical symbols: "<<x.label_char_count()<<" | Estimated memory: "<<x.estimated_bytes()<<" bytes\n";
}
static bool invariant(const Index& x){
    if(const auto* t=dynamic_cast<const StandardTrie*>(&x))return t->validate_invariants();
    return dynamic_cast<const RadixTree&>(x).validate_invariants();
}
static std::string tree(const Index& x){
    if(const auto* t=dynamic_cast<const StandardTrie*>(&x))return t->debug_dump();
    return dynamic_cast<const RadixTree&>(x).debug_dump();
}
static void lab(int mode){
    const std::vector<std::string> names=mode==1?std::vector<std::string>{"trie"}:
        mode==2?std::vector<std::string>{"radix"}:std::vector<std::string>{"trie","radix"};
    const std::vector<WeightedKey> sample{{"cart",20},{"car",10},{"cat",15},{"catalog",8},{"dog",5}};
    std::vector<std::unique_ptr<Index>> indexes;
    auto reset=[&](){
        indexes.clear();
        for(auto& name:names){
            auto x=ex::make_index(name);
            for(auto& item:sample)x->insert(item.first,item.second);
            indexes.push_back(std::move(x));
        }
    };
    reset();title(mode==3?"Compare both - interactive lab":label(names[0])+" - interactive lab");
    std::cout<<"Sample dictionary: car, cart, cat, catalog, dog\n";
    for(;;){
        std::cout<<"\n  1 Exact lookup         2 Prefix autocomplete\n"
                 <<"  3 Insert/update key   4 Delete key\n"
                 <<"  5 Print tree          6 Show metrics\n  7 Reset sample        0 Main menu\n";
        int op=number("Select: ",0,7);
        if(!op)return;
        if(op==7){reset();std::cout<<"Sample restored.\n";continue;}
        std::string key;int weight=1;
        if(op<=4)key=key_input(op==2);
        if(op==3){
            if(indexes.front()->size()>=500&&!indexes.front()->contains(key)){
                std::cout<<"Lab limit: 500 keys; use benchmark for larger datasets.\n";continue;
            }
            weight=number("Weight [1-1000000, default 1]: ",1,1000000,1);
        }
        std::optional<bool> previous;
        std::optional<std::vector<WeightedKey>> prior_top;
        for(std::size_t i=0;i<indexes.size();++i){
            auto& x=*indexes[i];std::cout<<"\n["<<label(names[i])<<"]\n";
            if(op==5){
                if(x.node_count()>2000||x.size()>100)std::cout<<"Tree too large; use metrics.\n";
                else std::cout<<tree(x);
                continue;
            }
            if(op==6){metrics(x);continue;}
            x.reset_stats();x.set_instrumentation(true);bool ok=false;
            if(op==1){ok=x.contains(key);std::cout<<(ok?"FOUND: ":"NOT FOUND: ")<<key<<'\n';}
            if(op==2){
                auto matches=x.enumerate(key);auto s=x.stats();x.set_instrumentation(false);
                auto top=x.top_k(key,10);
                std::cout<<"Matching keys: "<<matches.size()<<" | Top suggestions (max 10):\n";
                if(top.empty())std::cout<<"  (none)\n";
                for(auto& w:top)std::cout<<"  "<<w.first<<" (weight "<<w.second<<")\n";
                std::cout<<"Enumeration counters (ranking excluded):\n";counts(s);
                if(prior_top)check(*prior_top==top,"completion outputs differ");else prior_top=top;
                continue;
            }
            if(op==3){ok=x.insert(key,weight);std::cout<<(ok?"INSERTED: ":"UPDATED: ")<<key<<'\n';}
            if(op==4){ok=x.erase(key);std::cout<<(ok?"DELETED: ":"NOT FOUND: ")<<key<<'\n';}
            x.set_instrumentation(false);counts(x.stats());
            if(op>=3){metrics(x);check(invariant(x),"structure invariant failed");}
            if(previous.has_value())check(*previous==ok,"operation result mismatch");else previous=ok;
        }
        if(indexes.size()==2){
            check(indexes[0]->size()==indexes[1]->size(),"key count mismatch");
            if(op<=4)std::cout<<"CHECK: both structures agree.\n";
            if(op==6&&indexes[0]->node_count())
                std::cout<<std::fixed<<std::setprecision(2)<<"Radix node reduction: "
                         <<(1.0-double(indexes[1]->node_count())/indexes[0]->node_count())*100<<"%\n";
        }
    }
}
static std::uint64_t scan(Index& index,const std::string& query,bool expected){
    index.reset_stats();index.set_instrumentation(true);
    check(index.contains(query)==expected,"lookup result mismatch");
    index.set_instrumentation(false);return index.stats().sibling_inspections;
}
static void complexity(){
    title("Complexity: best / uniform average / worst");
    int d=number("Sibling degree d (2-26, default 26): ",2,26,26);
    int m=number("Worst path depth m (1-32, default 4): ",1,32,4);
    auto out=output_dir("complexity");
    std::ofstream csv(out/"results/rank.csv");check(bool(csv),"cannot open rank CSV");
    csv<<"structure,degree,depth,best_scans,uniform_mean,worst_scans,worst_path_scans\n";
    std::cout<<"\n"<<std::left<<std::setw(18)<<"Structure"<<std::right<<std::setw(10)<<"Best"
             <<std::setw(12)<<"Mean rank"<<std::setw(10)<<"Worst"<<std::setw(14)<<"Depth*degree"<<'\n';
    for(const std::string name:{"trie","radix"}){
        auto x=ex::make_index(name);
        for(int i=d-1;i>=0;--i)x->insert(std::string(1,char('a'+i)));
        auto best=scan(*x,"!",false);std::uint64_t sum=0;
        for(int i=0;i<d;++i)sum+=scan(*x,std::string(1,char('a'+i)),true);
        auto worst=scan(*x,"~",false);
        auto deep=ex::make_index(name);std::string path;
        for(int i=0;i<m;++i){for(int j=0;j<d;++j)deep->insert(path+char('a'+j));path+=char('a'+d-1);}
        auto depth=scan(*deep,path,true);double mean=double(sum)/d;
        check(best==1&&mean==(d+1)/2.0&&worst==std::uint64_t(d)&&depth==std::uint64_t(m)*d,"rank model failed");
        std::cout<<std::left<<std::setw(18)<<label(name)<<std::right<<std::setw(10)<<best
                 <<std::fixed<<std::setprecision(1)<<std::setw(12)<<mean<<std::setw(10)<<worst<<std::setw(14)<<depth<<'\n';
        csv<<name<<','<<d<<','<<m<<','<<best<<','<<mean<<','<<worst<<','<<depth<<'\n';
    }
    std::cout<<"\nExpected: Best = 1, Mean = (d+1)/2, Worst path = m*d.\n"
             <<"Uniform rank is a controlled assumption, not a natural traffic claim.\n";
    std::cout<<"\nSingle unbranched key - successful lookup\n"
             <<std::left<<std::setw(8)<<"Length"<<std::right<<std::setw(14)<<"Trie chars"
             <<std::setw(14)<<"Radix chars"<<std::setw(14)<<"Trie scans"<<std::setw(14)<<"Radix scans"<<'\n';
    std::ofstream lens(out/"results/query_length.csv");check(bool(lens),"cannot open length CSV");
    lens<<"length,trie_chars,radix_chars,trie_scans,radix_scans\n";
    for(int n:{8,16,32,64,128,256}){
        StandardTrie t;RadixTree r;std::string k(n,'x');t.insert(k);r.insert(k);scan(t,k,true);scan(r,k,true);
        auto a=t.stats(),b=r.stats();
        check(a.character_comparisons==std::uint64_t(n)&&b.character_comparisons==std::uint64_t(n)
              &&a.sibling_inspections==std::uint64_t(n)&&b.sibling_inspections==1,"length model failed");
        std::cout<<std::left<<std::setw(8)<<n<<std::right<<std::setw(14)<<a.character_comparisons
                 <<std::setw(14)<<b.character_comparisons<<std::setw(14)<<a.sibling_inspections
                 <<std::setw(14)<<b.sibling_inspections<<'\n';
        lens<<n<<','<<a.character_comparisons<<','<<b.character_comparisons<<','<<a.sibling_inspections<<','<<b.sibling_inspections<<'\n';
    }
    std::cout<<"PASS: rank and query-length predictions verified.\nCSV: "<<out.string()<<"/results\n";
}
static std::vector<ex::BenchRow> execute(const ex::DatasetCase& data,int mode,int rounds){
    std::vector<ex::BenchRow> result;
    if(mode==1||mode==3){std::cout<<"  Running Standard Trie..."<<std::endl;result.push_back(ex::run_one(data,"trie",rounds));}
    if(mode==2||mode==3){std::cout<<"  Running Radix Tree..."<<std::endl;result.push_back(ex::run_one(data,"radix",rounds));}
    if(mode==3)ex::validate_paired_results(result);
    return result;
}
static void table(const std::vector<ex::BenchRow>& rows,std::size_t hits){
    std::cout<<"\n"<<std::left<<std::setw(32)<<"Metric";
    for(auto& r:rows)std::cout<<std::right<<std::setw(18)<<label(r.structure);
    std::cout<<'\n'<<std::string(32+18*rows.size(),'-')<<'\n';
    auto print=[&](const char* name,auto f){
        std::cout<<std::left<<std::setw(32)<<name<<std::right;
        for(auto& r:rows)std::cout<<std::setw(18)<<f(r);
        std::cout<<'\n';
    };
    std::cout<<std::fixed<<std::setprecision(3);
    print("Stored keys",[](auto& r){return r.n;});
    print("Explicit nodes",[](auto& r){return r.node_count;});
    print("Estimated memory (KiB)",[](auto& r){return r.estimated_bytes/1024.0;});
    print("Estimated memory (bytes)",[](auto& r){return r.estimated_bytes;});
    print("Build median (ms)",[](auto& r){return r.build_median_ms;});
    print("Successful lookup (ns/query)",[](auto& r){return r.exact_hit_avg_ns;});
    print("Early miss (ns/query)",[](auto& r){return r.exact_first_miss_avg_ns;});
    print("Late miss (ns/query)",[](auto& r){return r.exact_miss_avg_ns;});
    print("Prefix lookup (ns/query)",[](auto& r){return r.prefix_loc_avg_ns;});
    print("Delete (ns/key)",[](auto& r){return r.delete_avg_ns;});
    print("Hit symbol attempts (total)",[](auto& r){return r.hit_stats.character_comparisons;});
    print("Hit node/edge visits (total)",[](auto& r){return r.hit_stats.node_visits;});
    print("Hit sibling scans (total)",[](auto& r){return r.hit_stats.sibling_inspections;});
    print("Early miss scans (total)",[](auto& r){return r.first_miss_stats.sibling_inspections;});
    print("Late miss scans (total)",[](auto& r){return r.miss_stats.sibling_inspections;});
    print("Build edge splits",[](auto& r){return r.build_stats.edge_splits;});
    print("Delete edge merges",[](auto& r){return r.delete_stats.edge_merges;});
    std::cout<<"\n"<<hits<<" successful queries in the counter batch.\n";
    if(rows.size()==2){
        auto& a=rows[0];auto& b=rows[1];std::cout<<std::setprecision(2)
           <<"Radix node reduction: "<<(1-double(b.node_count)/a.node_count)*100<<"%\n"
           <<"Radix memory reduction: "<<(1-double(b.estimated_bytes)/a.estimated_bytes)*100<<"% (negative = increase)\n";
    }
    std::cout<<"Memory is a structural estimate. Timings are current-machine measurements.\n";
}
static void benchmark(){
    title("Select performance benchmark");
    std::cout<<"  1 Random words (D0)\n  2 Shared stem (D2)\n  3 Early branching (D3)\n  4 Nested prefixes (D4)\n  0 Back\n";
    const int family=number("Dataset: ",0,4);if(!family)return;
    const std::vector<std::string> codes{"","D0","D2","D3","D4"};
    const auto sizes=family==3?std::vector<int>{100,500}:family==4?std::vector<int>{100,250,500,1000}:std::vector<int>{100,500,1000,5000,10000,50000};
    for(std::size_t i=0;i<sizes.size();++i)std::cout<<"  "<<i+1<<" "<<sizes[i]<<" keys\n";
    const int size=number("Size (0 back): ",0,int(sizes.size()));if(!size)return;
    int mode=number("Structure: 1 Trie, 2 Radix, 3 Both (default 3, 0 back): ",0,3,3);if(!mode)return;
    int rounds=number("Measured rounds (2-10, default 5): ",2,10,5);
    std::string id=codes[family]+"_"+std::to_string(sizes[size-1]);
    auto cases=ex::load_matrix("results");auto it=std::find_if(cases.begin(),cases.end(),[&](auto& d){return d.id==id;});
    check(it!=cases.end(),"dataset not found");const auto& d=*it;
    std::cout<<"\n"<<d.id<<" | "<<d.description<<'\n';
    auto result=execute(d,mode,rounds);auto out=output_dir(id);
    ex::write_dataset_files(out,{d});ex::write_benchmark_csv(out/"results/cpp_benchmarks.csv",result);
    if(mode==3)ex::write_comparison_summary(out,result);
    table(result,std::count_if(d.queries.begin(),d.queries.end(),[](auto& q){return q.type=='S';}));
    std::cout<<"PASS: checked against dictionary oracle.\nCSV and input data: "<<out.string()<<"/results\n";
}
static void vocabulary(){
    title("Real English vocabulary (bundled Hunspell)");
    int rounds=number("Measured rounds (2-10, default 5): ",2,10,5);
    auto out=output_dir("vocabulary");std::cout<<"Building both indexes and verifying words and prefixes..."<<std::endl;
    rd::run_wordlist(out,"datasets/real/hunspell/en_US.dic",rounds);
    std::ifstream in(out/"results/real_wordlist_summary.csv");check(bool(in),"cannot open vocabulary results");
    std::string s;std::getline(in,s);
    std::cout<<std::left<<std::setw(18)<<"Structure"<<std::right<<std::setw(12)<<"Nodes"
             <<std::setw(15)<<"Est. KiB"<<std::setw(14)<<"Build ms"<<std::setw(15)<<"Prefix us"<<'\n';
    int n=0;
    while(std::getline(in,s)){
        std::istringstream r(s);std::vector<std::string> c;std::string v;
        while(std::getline(r,v,','))c.push_back(v);
        check(c.size()==11,"malformed vocabulary row");
        std::cout<<std::left<<std::setw(18)<<label(c[1])<<std::right<<std::setw(12)<<c[8]
                 <<std::fixed<<std::setprecision(3)<<std::setw(15)<<std::stod(c[9])/1024.0
                 <<std::setw(14)<<std::stod(c[6])<<std::setw(15)<<std::stod(c[7])<<'\n';++n;
    }
    check(n==2,"missing paired vocabulary data");
    std::cout<<"PASS: all words and derived positive prefixes.\nCSV: "<<out.string()<<"/results/real_wordlist_summary.csv\n";
}
static void full(){
    title("Full synthetic benchmark - 24 paired datasets");
    if(!number("Run full experiment? 1 Yes, 0 Back: ",0,1))return;
    int rounds=number("Measured rounds (2-10, default 5): ",2,10,5);
    auto cases=ex::load_matrix("results");auto out=output_dir("full");ex::write_dataset_files(out,cases);
    std::vector<ex::BenchRow> all;
    for(std::size_t i=0;i<cases.size();++i){
        std::cout<<"\n["<<i+1<<"/"<<cases.size()<<"] "<<cases[i].id<<'\n';
        auto r=execute(cases[i],3,rounds);
        std::cout<<"  Nodes: "<<r[0].node_count<<" vs "<<r[1].node_count
                 <<" | Est. KiB: "<<std::fixed<<std::setprecision(2)<<r[0].estimated_bytes/1024.0<<" vs "<<r[1].estimated_bytes/1024.0
                 <<" | Build ms: "<<r[0].build_median_ms<<" vs "<<r[1].build_median_ms<<'\n';
        all.insert(all.end(),r.begin(),r.end());
    }
    ex::validate_paired_results(all);ex::write_benchmark_csv(out/"results/cpp_benchmarks.csv",all);
    ex::write_comparison_summary(out,all);ex::write_scaling_analysis(out,all);
    std::cout<<"PASS: "<<cases.size()<<" paired datasets, "<<all.size()<<" measurements.\nCSV and input data: "<<out.string()<<"/results\n";
}
int main(){
    try{
        title("LOCAL HOST | Query Auto-Completion Lab");
        std::cout<<"C++17 | Standard Trie and Radix Tree | Live results\n";
        for(;;){
            std::cout<<"\nMAIN MENU\n  1 Standard Trie lab\n  2 Radix Tree lab\n  3 Compare both (interactive)\n"
                     <<"  4 Complexity validation (best / average / worst)\n"
                     <<"  5 Select dataset and run performance benchmark\n  6 Real English vocabulary benchmark\n"
                     <<"  7 Full synthetic benchmark (24 paired datasets)\n  0 Exit\n";
            int choice=number("Select: ",0,7);if(!choice)break;
            try{
                if(choice<=3)lab(choice);else if(choice==4)complexity();else if(choice==5)benchmark();
                else if(choice==6)vocabulary();else full();
            }catch(const std::exception& e){std::cerr<<"ERROR: "<<e.what()<<"\nReturning to main menu.\n";}
        }
        std::cout<<"Session ended. Benchmark CSVs remain under output/.\n";
    }catch(const EndOfInput&){std::cout<<"\nInput ended. Goodbye.\n";}
    return 0;
}
