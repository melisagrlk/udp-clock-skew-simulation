#ifndef CSV_LOGGER_HPP
#define CSV_LOGGER_HPP

#include <cstdint>
#include <fstream>
#include <string>

namespace clockskew {

struct MeasurementRecord {
    std::uint64_t packet_index;
    std::uint32_t device_id;
    std::uint32_t sequence_number;
    std::uint64_t sender_timestamp_ns;
    std::uint64_t receiver_timestamp_ns;
    std::int64_t time_difference_ns;
    std::uint32_t packet_size_bytes;
    std::string sequence_status;
};

class CsvLogger {
public:
    explicit CsvLogger(const std::string& file_path);

    ~CsvLogger() = default;

    CsvLogger(const CsvLogger&) = delete;
    CsvLogger& operator=(const CsvLogger&) = delete;

    void log(const MeasurementRecord& record);

    void flush();

    void close();

    bool is_open() const;

    std::uint64_t get_record_count() const;

private:
    std::ofstream file_;
    std::uint64_t record_count_ = 0;
};

} // namespace clockskew

#endif
