#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <map>
#include <set>
#include <tuple>
#include <array>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <stdexcept>
#include <string>
using namespace std;
namespace fs = std::filesystem;
using Row = vector<string>;
using Key = tuple<string,string,int,int>;
using Group = tuple<string,string,int>;
using Cell = tuple<string,int,int,int>;
void require(bool ok, const string& msg) { if(!ok) throw runtime_error(msg); }
Row split(const string& s) { Row r; string v; istringstream in(s); while(getline(in,v,',')) r.push_back(v); return r; }
vector<Row> read(const fs::path& p,const string& header,size_t count) {
    ifstream in(p); string line; require(bool(getline(in,line)) && line==header,"Header: "+p.string());
    vector<Row> rows; while(getline(in,line)) { auto r=split(line); require(r.size()==split(header).size(),"Columns: "+p.string()); rows.push_back(r); }
    require(!in.bad() && rows.size()==count,"Row count: "+p.string()); return rows;
}
double num(const string& s) { size_t n=0; double v=stod(s,&n); require(n==s.size() && isfinite(v),"Invalid number: "+s); return v; }
int integer(const string& s) { double v=num(s); require(v>=0 && v<=1000000 && floor(v)==v,"Invalid integer: "+s); return static_cast<int>(v); }
void equal(double a,double b) { require(abs(a-b)<=1e-7,"Numeric mismatch"); }
struct Metrics { int total=0,correct=0,incorrect=0,unknown=0,ambiguous=0; };
void add(Metrics& m,int actual,int predicted,const string& status) {
    ++m.total; if(status=="UNKNOWN") ++m.unknown; else if(status=="AMBIGUOUS") ++m.ambiguous; else if(actual==predicted) ++m.correct; else ++m.incorrect;
}
void verify_metrics(const Row& r,size_t i,const Metrics& m) {
    const array<int,5> counts={m.total,m.correct,m.incorrect,m.unknown,m.ambiguous};
    for(size_t j=0;j<counts.size();++j) require(integer(r[i+j])==counts[j],"Metric count mismatch");
    int accepted=m.correct+m.incorrect;
    equal(num(r[i+5]),100.0*m.correct/m.total); equal(num(r[i+6]),100.0*accepted/m.total);
    if(accepted) equal(num(r[i+7]),100.0*m.correct/accepted); else require(r[i+7]=="NA","Expected NA");
}
int main(int argc,char** argv) {
 try {
    require(argc==3,"Usage: test_classification_validation <estimates_csv> <output_dir>");
    const fs::path root=argv[2];
    const array<double,4> refs={25,-15,50,-40};
    const set<int> tolerances={1,2,3,5,10,15,20};
    const set<string> experiments={"J0_disabled","J1_constant_5ms","J2_uniform_0_5ms","J3_uniform_2ms","J4_uniform_5ms","J5_uniform_10ms","J6_normal"};
    const set<string> methods={"RAW","FILTERED"};
    auto input=read(argv[1],"experiment_id,device_id,method,configured_skew_ppm,estimated_skew_ppm,signed_error_ppm,absolute_error_ppm,relative_error_percent,sample_count,duration_seconds,slope,intercept_ns,r_squared,rmse_ns,mae_ns",56);
    map<tuple<string,string,int>,double> estimates;
    for(const auto& r:input) {
        int id=integer(r[1]); require(id>=1 && id<=4 && experiments.count(r[0]) && methods.count(r[2]),"Input key");
        equal(num(r[3]),refs[id-1]); require(estimates.emplace(make_tuple(r[0],r[2],id),num(r[4])).second,"Duplicate input");
    }
    cout<<"[PASS] 56 unique input estimates\n";
    auto details=read(root/"classification_results.csv","experiment_id,method,tolerance_ppm,actual_device_id,estimated_skew_ppm,nearest_device_id,predicted_device_id,reference_skew_ppm,distance_ppm,status,correct",392);
    set<Key> seen; map<Group,Metrics> metrics; map<Cell,int> cells;
    for(const auto& r:details) {
        int t=integer(r[2]),actual=integer(r[3]); require(tolerances.count(t),"Tolerance");
        double x=estimates.at({r[0],r[1],actual}); equal(num(r[4]),x);
        require(seen.emplace(r[0],r[1],t,actual).second,"Duplicate classification");
        vector<pair<double,int>> distances; for(int i=0;i<4;++i) distances.emplace_back(abs(x-refs[i]),i+1);
        sort(distances.begin(),distances.end()); auto [d,nearest]=distances.front();
        string status="MATCHED"; int predicted=nearest;
        if(d>t) { status="UNKNOWN"; predicted=0; }
        else if(distances[1].first<=t && abs(distances[1].first-d)<=1e-9) { status="AMBIGUOUS"; predicted=0; }
        require(integer(r[5])==nearest && integer(r[6])==predicted && r[9]==status && integer(r[10])==(predicted==actual),"Classification mismatch");
        equal(num(r[7]),refs[nearest-1]); equal(num(r[8]),d);
        add(metrics[{"",r[1],t}],actual,predicted,status); add(metrics[{r[0],r[1],t}],actual,predicted,status); ++cells[{r[1],t,actual,predicted}];
    }
    cout<<"[PASS] 392 independent classifications\n";
    const string mh="total,correct,incorrect,unknown,ambiguous,accuracy_percent,coverage_percent,accepted_accuracy_percent";
    for(bool per:{false,true}) {
        auto rows=read(root/(per?"experiment_accuracy.csv":"tolerance_summary.csv"),(per?"experiment_id,method,tolerance_ppm,":"method,tolerance_ppm,")+mh,per?98:14);
        set<Group> keys;
        for(const auto& r:rows) { size_t i=per?1:0; Group k={per?r[0]:"",r[i],integer(r[i+1])}; require(keys.insert(k).second,"Duplicate metrics"); if(per) require(experiments.count(r[0]),"Invalid experiment"); verify_metrics(r,i+2,metrics.at(k)); }
        cout<<"[PASS] "<<(per?98:14)<<" metric summaries\n";
    }
    auto matrix=read(root/"confusion_matrix.csv","method,tolerance_ppm,actual_device_id,predicted_device_id,count",280);
    set<Cell> matrix_keys;
    for(const auto& r:matrix) { int t=integer(r[1]),a=integer(r[2]),p=integer(r[3]); require(methods.count(r[0]) && tolerances.count(t) && a>=1 && a<=4 && p<=4,"Invalid matrix key"); Cell k={r[0],t,a,p}; require(matrix_keys.insert(k).second && integer(r[4])==cells[k],"Matrix mismatch"); }
    cout<<"[PASS] 280 confusion matrix cells\nOverall result: PASS\n"; return 0;
 } catch(const exception& e) { cerr<<"[FAIL] "<<e.what()<<'\n'; return 1; }
}
