#include "minimum_offset_filter.hpp"
#include "ols_regression.hpp"
#include "device_classifier.hpp"
#include <iostream>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <filesystem>
#include <map>
#include <vector>
#include <stdexcept>
#include <cmath>
#include <limits>
#include <locale>
#include <algorithm>
using namespace clockskew;
namespace fs = std::filesystem;
using Row = std::vector<std::string>;
Row split(const std::string& s) {
    Row r; std::stringstream ss(s); std::string v;
    while (std::getline(ss,v,',')) r.push_back(v);
    return r;
}
unsigned long long u(const std::string& s) {
    if(s.empty() || s.find_first_not_of("0123456789")!=std::string::npos) throw std::runtime_error("Invalid unsigned integer");
    return std::stoull(s);
}
long long si(const std::string& s) {
    std::size_t n; auto v=std::stoll(s,&n); if(n!=s.size()) throw std::runtime_error("Invalid integer"); return v;
}
double num(const std::string& s) {
    std::size_t n; double v=std::stod(s,&n); if(n!=s.size() || !std::isfinite(v)) throw std::runtime_error("Invalid number"); return v;
}
std::ifstream input(const fs::path& p,const std::string& header) {
    std::ifstream f(p); std::string line;
    if(!std::getline(f,line)||line!=header) throw std::runtime_error("Invalid header: "+p.string());
    return f;
}
std::ofstream output(const fs::path& p,const std::string& header) {
    std::ofstream f(p); if(!f) throw std::runtime_error("Cannot write: "+p.string());
    f.imbue(std::locale::classic()); f<<std::fixed<<std::setprecision(9)<<header<<'\n'; return f;
}
int main(int argc,char** argv) {
 try {
    if(argc!=5) throw std::runtime_error("Usage: experiment_analysis receiver.csv device_profiles.csv packet_count output_dir");
    auto count=u(argv[3]); if(count<2||count>100000) throw std::runtime_error("Invalid packet count");
    auto pf=input(argv[2],"device_id,configured_skew_ppm,configured_offset_ns");
    std::vector<DeviceProfile> profiles; std::map<unsigned,double> truth; std::string line;
    while(std::getline(pf,line)) {
        auto r=split(line); if(r.size()!=3) throw std::runtime_error("Invalid profile row");
        auto id=u(r[0]); if(!id||id>UINT32_MAX) throw std::runtime_error("Invalid ID");
        double skew=num(r[1]); si(r[2]);
        if(!truth.emplace(id,skew).second) throw std::runtime_error("Duplicate profile");
        profiles.push_back({static_cast<std::uint32_t>(id),skew});
    }
    if(pf.bad()||profiles.empty()) throw std::runtime_error("Invalid profiles");
    DeviceClassifier classifier(profiles);
    auto f=input(argv[1],"packet_index,device_id,sequence_number,sender_timestamp_ns,receiver_timestamp_ns,time_difference_ns,packet_size_bytes,sequence_status");
    std::vector<RawMeasurement> raw; std::map<unsigned,unsigned long long> seq; unsigned long long last=0;
    while(std::getline(f,line)) {
        auto r=split(line); if(r.size()!=8) throw std::runtime_error("Invalid measurement row");
        auto idx=u(r[0]),id=u(r[1]),q=u(r[2]),s=u(r[3]),t=u(r[4]);
        if(idx!=raw.size()+1||id>UINT32_MAX||!truth.count(id)||q>count||q!=++seq[id]||s>INT64_MAX||t>INT64_MAX||t<last||u(r[6])!=20||r[7]!="IN_ORDER"||si(r[5])!=static_cast<long long>(t)-static_cast<long long>(s)) throw std::runtime_error("Invalid measurement at row "+std::to_string(idx));
        last=t; raw.push_back({static_cast<std::uint32_t>(id),static_cast<std::uint32_t>(q),s,t});
    }
    if(f.bad()) throw std::runtime_error("Read failure");
    for(auto p:profiles) if(seq[p.device_id]!=count) throw std::runtime_error("Incomplete device data");
    MinimumOffsetFilter filter(10000000000ULL); auto norm=filter.normalize(raw); auto selected=filter.filter(norm);
    std::map<unsigned,std::vector<RegressionPoint>> rp,fp;
    for(auto n:norm) rp[n.device_id].push_back({n.elapsed_time_ns,n.relative_offset_ns});
    for(auto n:selected) fp[n.device_id].push_back({n.elapsed_time_ns,n.minimum_offset_ns});
    OLSRegression ols;
    struct Estimate {unsigned id; std::string method; RegressionResult fit;};
    std::vector<Estimate> estimates;
    for(auto p:profiles) { estimates.push_back({p.device_id,"RAW",ols.fit(rp.at(p.device_id))}); estimates.push_back({p.device_id,"FILTERED",ols.fit(fp.at(p.device_id))}); }
    fs::path dir=argv[4]; fs::create_directories(dir);
    auto e=output(dir/"skew_estimates.csv","device_id,method,configured_skew_ppm,estimated_skew_ppm,absolute_error_ppm,sample_count,duration_seconds,r_squared,rmse_ns,mae_ns");
    auto c=output(dir/"classification_results.csv","device_id,method,tolerance_ppm,estimated_skew_ppm,predicted_device_id,distance_ppm,status,correct");
    auto n=output(dir/"normalized.csv","device_id,sequence_number,elapsed_time_ns,relative_offset_ns");
    auto w=output(dir/"filtered.csv","device_id,window_index,window_start_ns,window_end_ns,elapsed_time_ns,minimum_offset_ns,sequence_number,samples_in_window");
    for(auto x:norm) n<<x.device_id<<','<<x.sequence_number<<','<<x.elapsed_time_ns<<','<<x.relative_offset_ns<<'\n';
    for(auto x:selected) w<<x.device_id<<','<<x.window_index<<','<<x.window_start_ns<<','<<x.window_end_ns<<','<<x.elapsed_time_ns<<','<<x.minimum_offset_ns<<','<<x.sequence_number<<','<<x.samples_in_window<<'\n';
    for(const auto& x:estimates) {
        const auto& a=x.fit; double ref=truth.at(x.id);
        e<<x.id<<','<<x.method<<','<<ref<<','<<a.estimated_skew_ppm<<','<<std::abs(a.estimated_skew_ppm-ref)<<','<<a.sample_count<<','<<a.duration_seconds<<','<<a.r_squared<<','<<a.rmse_ns<<','<<a.mae_ns<<'\n';
        for(double tol:{1.,2.,3.,5.,10.,15.,20.}) {
            classifier.set_tolerance_ppm(tol); auto z=classifier.classify(a.estimated_skew_ppm);
            const char* status=z.status==ClassificationStatus::MATCHED?"MATCHED":z.status==ClassificationStatus::UNKNOWN?"UNKNOWN":"AMBIGUOUS";
            c<<x.id<<','<<x.method<<','<<tol<<','<<a.estimated_skew_ppm<<','<<z.predicted_device_id<<','<<z.distance_ppm<<','<<status<<','<<(z.predicted_device_id==x.id)<<'\n';
        }
    }
    e.close();c.close();n.close();w.close(); if(!e||!c||!n||!w) throw std::runtime_error("Output failure");
    std::cout<<"Raw measurements: "<<raw.size()<<"\nFiltered measurements: "<<selected.size()<<"\nSkew estimates: "<<estimates.size()<<"\nClassifications: "<<estimates.size()*7<<"\nOverall result: PASS\n";
    return 0;
 } catch(const std::exception& e) {std::cerr<<"ERROR: "<<e.what()<<'\n'; return 1;}
}
