#include "device_classifier.hpp"
#include <iostream>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <filesystem>
#include <vector>
#include <map>
#include <set>
#include <tuple>
#include <cmath>
#include <stdexcept>
#include <locale>
#include <string>

using namespace clockskew;
namespace fs = std::filesystem;

const std::vector<DeviceProfile> profiles = {
    {1,25.0}, {2,-15.0}, {3,50.0}, {4,-40.0}
};
const std::vector<double> tolerances = {1,2,3,5,10,15,20};
const std::set<std::string> experiments = {
    "J0_disabled", "J1_constant_5ms", "J2_uniform_0_5ms",
    "J3_uniform_2ms", "J4_uniform_5ms", "J5_uniform_10ms", "J6_normal"
};
const std::vector<std::string> methods = {"RAW", "FILTERED"};

struct Estimate {
    std::string experiment, method;
    std::uint32_t actual_id;
    double skew;
};
struct Metrics {
    unsigned total=0, correct=0, incorrect=0, unknown=0, ambiguous=0;
    void add(const ClassificationResult& r, std::uint32_t actual) {
        ++total;
        switch(r.status) {
        case ClassificationStatus::MATCHED:
            if(r.predicted_device_id == actual) ++correct;
            else ++incorrect;
            break;
        case ClassificationStatus::UNKNOWN: ++unknown; break;
        case ClassificationStatus::AMBIGUOUS: ++ambiguous; break;
        }
    }
};

std::vector<std::string> split(const std::string& line) {
    std::vector<std::string> fields;
    std::istringstream stream(line);
    std::string field;
    while(std::getline(stream,field,',')) fields.push_back(field);
    return fields;
}

double number(const std::string& s) {
    std::size_t used=0;
    double v=std::stod(s,&used);
    if(used!=s.size() || !std::isfinite(v))
        throw std::runtime_error("Invalid numeric field: " + s);
    return v;
}

std::vector<Estimate> read_estimates(const fs::path& path) {
    std::ifstream in(path);
    std::string line;
    const std::string header =
        "experiment_id,device_id,method,configured_skew_ppm,estimated_skew_ppm,"
        "signed_error_ppm,absolute_error_ppm,relative_error_percent,sample_count,"
        "duration_seconds,slope,intercept_ns,r_squared,rmse_ns,mae_ns";
    if(!std::getline(in,line) || line!=header)
        throw std::runtime_error("Invalid input header or missing input file.");
    std::vector<Estimate> rows;
    std::set<std::tuple<std::string,std::string,std::uint32_t>> seen;
    while(std::getline(in,line)) {
        auto f=split(line);
        if(f.size()!=15 || !experiments.count(f[0]) ||
           (f[2]!="RAW" && f[2]!="FILTERED") ||
           f[1].size()!=1 || f[1][0]<'1' || f[1][0]>'4')
            throw std::runtime_error("Invalid estimate row.");
        auto id=static_cast<std::uint32_t>(f[1][0]-'0');
        if(!seen.emplace(f[0],f[2],id).second)
            throw std::runtime_error("Duplicate estimate row.");
        if(number(f[3])!=profiles.at(id-1).reference_skew_ppm)
            throw std::runtime_error("Unexpected ground truth skew.");
        rows.push_back({f[0],f[2],id,number(f[4])});
    }
    if(in.bad() || rows.size()!=56)
        throw std::runtime_error("Expected 56 unique estimates.");
    return rows;
}

const char* status_name(ClassificationStatus s) {
    switch(s) {
    case ClassificationStatus::MATCHED: return "MATCHED";
    case ClassificationStatus::UNKNOWN: return "UNKNOWN";
    case ClassificationStatus::AMBIGUOUS: return "AMBIGUOUS";
    }
    throw std::runtime_error("Invalid classification status.");
}

std::ofstream output(const fs::path& path) {
    std::ofstream out(path);
    if(!out) throw std::runtime_error("Cannot open " + path.string());
    out.imbue(std::locale::classic());
    out << std::fixed << std::setprecision(9);
    return out;
}

void write_metrics(std::ostream& out,const Metrics& m) {
    const unsigned accepted=m.correct+m.incorrect;
    out << m.total << ',' << m.correct << ',' << m.incorrect << ','
        << m.unknown << ',' << m.ambiguous << ','
        << 100.0*m.correct/m.total << ',' << 100.0*accepted/m.total << ',';
    if(accepted) out << 100.0*m.correct/accepted;
    else out << "NA";
    out << '\n';
}

int main(int argc,char** argv) {
    try {
        if(argc!=3) {
            std::cerr << "Usage: classification_analysis <estimates_csv> <output_dir>\n";
            return 1;
        }
        const auto rows=read_estimates(argv[1]);
        const fs::path root=argv[2];
        fs::create_directories(root);
        auto detail=output(root/"classification_results.csv");
        auto summary=output(root/"tolerance_summary.csv");
        auto accuracy=output(root/"experiment_accuracy.csv");
        auto matrix=output(root/"confusion_matrix.csv");
        detail << "experiment_id,method,tolerance_ppm,actual_device_id,estimated_skew_ppm,nearest_device_id,predicted_device_id,reference_skew_ppm,distance_ppm,status,correct\n";
        const std::string metrics_header="total,correct,incorrect,unknown,ambiguous,accuracy_percent,coverage_percent,accepted_accuracy_percent\n";
        summary << "method,tolerance_ppm," << metrics_header;
        accuracy << "experiment_id,method,tolerance_ppm," << metrics_header;
        matrix << "method,tolerance_ppm,actual_device_id,predicted_device_id,count\n";
        DeviceClassifier classifier(profiles);
        unsigned count=0;
        std::cout << "Classification Analysis\n=======================\n";
        for(double tolerance:tolerances) {
            classifier.set_tolerance_ppm(tolerance);
            for(const auto& method:methods) {
                Metrics overall;
                std::map<std::string,Metrics> per_experiment;
                std::map<std::pair<unsigned,unsigned>,unsigned> confusion;
                for(const auto& row:rows) {
                    if(row.method!=method) continue;
                    // Only the estimated skew is passed to the classifier.
                    const auto r=classifier.classify(row.skew);
                    overall.add(r,row.actual_id);
                    per_experiment[row.experiment].add(r,row.actual_id);
                    ++confusion[{row.actual_id,r.predicted_device_id}];
                    detail << row.experiment << ',' << method << ',' << tolerance << ','
                           << row.actual_id << ',' << row.skew << ',' << r.nearest_device_id
                           << ',' << r.predicted_device_id << ',' << r.reference_skew_ppm
                           << ',' << r.distance_ppm << ',' << status_name(r.status) << ','
                           << (r.status==ClassificationStatus::MATCHED && r.predicted_device_id==row.actual_id ? 1:0) << '\n';
                    ++count;
                }
                summary << method << ',' << tolerance << ',';
                write_metrics(summary,overall);
                for(const auto& entry:per_experiment) {
                    accuracy << entry.first << ',' << method << ',' << tolerance << ',';
                    write_metrics(accuracy,entry.second);
                }
                for(unsigned actual=1;actual<=4;++actual)
                    for(unsigned predicted=0;predicted<=4;++predicted)
                        matrix << method << ',' << tolerance << ',' << actual << ','
                               << predicted << ',' << confusion[{actual,predicted}] << '\n';
                std::cout << method << " | tolerance: " << tolerance
                          << " ppm | correct: " << overall.correct << '/' << overall.total
                          << " | incorrect: " << overall.incorrect
                          << " | unknown: " << overall.unknown
                          << " | ambiguous: " << overall.ambiguous << '\n';
            }
        }
        for(auto* stream:{&detail,&summary,&accuracy,&matrix}) {
            stream->close();
            if(!*stream) throw std::runtime_error("Output write failure.");
        }
        std::cout << "\nInput estimates: " << rows.size() << "\nClassifications: " << count
                  << "\nOutput CSV files: 4\nOverall result: PASS\n";
        return 0;
    } catch(const std::exception& e) {
        std::cerr << "ERROR: " << e.what() << '\n';
        return 1;
    }
}
