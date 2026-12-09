#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <numeric>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>
namespace fs = std::filesystem;
using I = std::int64_t;
using Key = std::tuple<I,I,I>;
using Row = std::vector<std::string>;
void require(bool ok, const std::string& msg) { if (!ok) throw std::runtime_error(msg); }
I integer(const std::string& s) { std::size_t n=0; I v=std::stoll(s,&n); require(n==s.size(),"Invalid integer: "+s); return v; }
double real(const std::string& s) { std::size_t n=0; double v=std::stod(s,&n); require(n==s.size() && std::isfinite(v),"Invalid number: "+s); return v; }
std::vector<Row> read_csv(const fs::path& p,const std::string& header,std::size_t columns) {
    std::ifstream f(p); require(bool(f),"Cannot open "+p.string());
    std::string line; require(bool(std::getline(f,line)),"Empty CSV: "+p.string());
    if (!line.empty() && line.back()=='\r') line.pop_back();
    require(line==header,"Invalid header: "+p.string());
    std::vector<Row> rows;
    while(std::getline(f,line)) { if (!line.empty() && line.back()=='\r') line.pop_back();
        Row r; std::stringstream ss(line); std::string field;
        while(std::getline(ss,field,',')) r.push_back(field);
        require(r.size()==columns && !line.empty() && line.back()!=',',"Invalid row: "+p.string());
        rows.push_back(r);
    }
    require(!f.bad(),"Read error: "+p.string()); return rows;
}
struct Config { double skew; std::string mode; I limit; double mean,sd; I seed; };
struct Sender { I requested,actual,error; };
struct Samples { std::vector<double> requested,actual,error,difference; void add(const Sender& s,I d) { requested.push_back(s.requested/1e6); actual.push_back(s.actual/1e6); error.push_back(s.error/1e6); difference.push_back(d/1e6); } };
void stats(std::ostream& out,std::vector<double> v) {
    require(v.size()>1,"Insufficient samples"); std::sort(v.begin(),v.end());
    double mean=std::accumulate(v.begin(),v.end(),0.0)/v.size(), ss=0;
    for(double x:v) ss+=(x-mean)*(x-mean);
    double var=ss/(v.size()-1); auto n=v.size();
    double median=(v[(n-1)/2]+v[n/2])/2;
    out<<','<<n<<','<<v.front()<<','<<v.back()<<','<<mean<<','<<median<<','<<var<<','<<std::sqrt(var)<<','<<v.back()-v.front()<<','<<v[static_cast<std::size_t>(std::ceil(.95*n))-1];
}
void header(std::ostream& o,bool device) {
    o<<"experiment_id"; if(device) o<<",device_id,configured_skew_ppm";
    for(const std::string metric:{"requested","actual","wait_error","receiver_difference"}) {
        for(const std::string suffix:{"count","min_ms","max_ms","mean_ms","median_ms","variance_ms2","stddev_ms","range_ms","p95_ms"}) o<<','<<metric<<'_'<<suffix;
    } o<<'\n';
}
void write_stats(std::ostream& o,const Samples& s) { stats(o,s.requested); stats(o,s.actual); stats(o,s.error); stats(o,s.difference); o<<'\n'; }
int main(int argc,char** argv) {
 try {
    require(argc==1 || argc==3,"Usage: jitter_analysis [experiment_root results_dir]");
    fs::path root=argc==3?argv[1]:"data/day09/experiments", dest=argc==3?argv[2]:"results";
    std::ostringstream summary,devices,validation;
    for(auto* o:{&summary,&devices,&validation}) *o<<std::fixed<<std::setprecision(9);
    header(summary,false); header(devices,true);
    validation<<"experiment_id,sender_records,receiver_records,matched_records,unmatched_records,result\n";
    const std::vector<std::string> names={"J0_disabled","J1_constant_5ms","J2_uniform_0_5ms","J3_uniform_2ms","J4_uniform_5ms","J5_uniform_10ms","J6_normal"};
    const std::vector<std::string> modes={"disabled","constant","uniform","uniform","uniform","uniform","normal"};
    const std::vector<I> limits={0,5000000,500000,2000000,5000000,10000000,10000000};
    const std::vector<double> skews={25,-15,50,-40};
    for(std::size_t e=0;e<names.size();++e) {
        const auto& name=names[e]; auto dir=root/name; std::cout<<"Analyzing "<<name<<std::endl;
        auto cfg=read_csv(dir/"configuration.csv","experiment_id,device_id,configured_skew_ppm,configured_offset_ns,jitter_mode,delay_ns,mean_ns,stddev_ns,seed,packet_count,interval_ms",11);
        require(cfg.size()==4,"Expected four configurations"); std::map<I,Config> configs;
        for(const auto& r:cfg) { I id=integer(r[1]); require(id>=1 && id<=4,"Invalid device ID");
            Config c{real(r[2]),r[4],integer(r[5]),real(r[6]),real(r[7]),integer(r[8])};
            require(r[0]==name && c.skew==skews[id-1] && integer(r[3])==0 && c.mode==modes[e] && c.limit==limits[e] && c.mean==(e==6?5000000:0) && c.sd==(e==6?2000000:1) && c.seed==42+id && integer(r[9])==600 && integer(r[10])==100,"Unexpected configuration: "+name);
            require(configs.emplace(id,c).second,"Duplicate configuration"); }
        std::map<Key,Sender> senders; std::set<Key> matched; std::map<I,Samples> per; Samples all;
        for(const auto& [id,c]:configs) {
            auto rows=read_csv(dir/("device"+std::to_string(id)+".csv"),"device_id,sequence_number,sender_timestamp_ns,requested_delay_ns,actual_delay_ns,wait_error_ns,send_success",7);
            require(rows.size()==600,"Expected 600 sender rows"); std::set<I> seqs;
            for(const auto& r:rows) { I seq=integer(r[1]), ts=integer(r[2]); Sender s{integer(r[3]),integer(r[4]),integer(r[5])};
                require(integer(r[0])==id && seq>=1 && seq<=600 && ts>=0 && seqs.insert(seq).second,"Invalid sender identity/sequence");
                require(s.requested>=0 && s.requested<=c.limit && s.actual>=0 && s.error==s.actual-s.requested && integer(r[6])==1,"Invalid sender measurement");
                require(c.mode!="constant" || s.requested==c.limit,"Invalid constant delay");
                require(s.requested!=0 || s.actual==0,"Unexpected wait for zero delay");
                require(senders.emplace(Key{id,seq,ts},s).second,"Duplicate sender key"); }
        }
        auto rows=read_csv(dir/"receiver.csv","packet_index,device_id,sequence_number,sender_timestamp_ns,receiver_timestamp_ns,time_difference_ns,packet_size_bytes,sequence_status",8);
        require(rows.size()==2400,"Expected 2400 receiver rows"); I index=0,previous=0; std::map<I,I> last_seq;
        for(const auto& r:rows) { I id=integer(r[1]),seq=integer(r[2]),s=integer(r[3]),t=integer(r[4]),d=integer(r[5]);
            require(integer(r[0])==++index && s>=0 && t>=previous && d==t-s && integer(r[6])==20 && r[7]=="IN_ORDER","Invalid receiver measurement"); previous=t;
            require(configs.count(id)==1 && seq==++last_seq[id],"Invalid receiver sequence");
            Key k{id,seq,s}; auto it=senders.find(k); require(it!=senders.end() && matched.insert(k).second,"Missing or duplicate match");
            per[id].add(it->second,d); all.add(it->second,d);
        }
        require(matched.size()==senders.size(),"Unmatched sender records");
        for(const auto& [id,c]:configs) { require(per[id].requested.size()==600,"Incorrect per-device count"); devices<<name<<','<<id<<','<<c.skew; write_stats(devices,per[id]); }
        summary<<name; write_stats(summary,all);
        validation<<name<<','<<senders.size()<<','<<rows.size()<<','<<matched.size()<<",0,PASS\n";
        std::cout<<"[PASS] "<<matched.size()<<" matched packets\n";
    }
    fs::create_directories(dest);
    auto save=[&](const std::string& name,const std::ostringstream& data){ std::ofstream f(dest/name); require(bool(f),"Cannot write "+name); f<<data.str(); f.close(); require(!f.fail(),"Write failed: "+name); };
    save("day09_jitter_summary.csv",summary); save("day09_device_statistics.csv",devices); save("day09_matching_validation.csv",validation);
    std::cout<<"[PASS] All seven experiments: 16800 matched packets\n"; return 0;
 } catch(const std::exception& e) { std::cerr<<"Error: "<<e.what()<<'\n'; return 1; }
}
