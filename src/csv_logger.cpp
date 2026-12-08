#include "csv_logger.hpp"

#include <stdexcept>
#include <locale>

namespace clockskew {

CsvLogger::CsvLogger(const std::string& file_path) {
    file_.imbue(std::locale::classic());

    file_.open(
        file_path,
        std::ios::out | std::ios::trunc
    );

    if (!file_.is_open() || !file_) {
        throw std::runtime_error(
            "Could not open CSV file: " + file_path
        );
    }

    file_ << "packet_index,"
          << "device_id,"
          << "sequence_number,"
          << "sender_timestamp_ns,"
          << "receiver_timestamp_ns,"
          << "time_difference_ns,"
          << "packet_size_bytes,"
          << "sequence_status\n";

    flush();
}

void CsvLogger::log(const MeasurementRecord& record) {
    if (!file_.is_open()) {
        throw std::runtime_error(
            "Cannot write to a closed CSV file."
        );
    }

    if (record.sequence_status != "IN_ORDER" &&
        record.sequence_status != "DUPLICATE" &&
        record.sequence_status != "OUT_OF_ORDER" &&
        record.sequence_status != "SEQUENCE_GAP") {
        throw std::invalid_argument(
            "Invalid sequence status."
        );
    }

    file_ << record.packet_index << ","
          << record.device_id << ","
          << record.sequence_number << ","
          << record.sender_timestamp_ns << ","
          << record.receiver_timestamp_ns << ","
          << record.time_difference_ns << ","
          << record.packet_size_bytes << ","
          << record.sequence_status << "\n";

    if (!file_) {
        throw std::runtime_error(
            "Failed to write CSV record."
        );
    }

    ++record_count_;
}

void CsvLogger::flush() {
    if (!file_.is_open()) {
        throw std::runtime_error(
            "Cannot flush a closed CSV file."
        );
    }

    file_.flush();

    if (!file_) {
        throw std::runtime_error(
            "Failed to flush CSV file."
        );
    }
}

void CsvLogger::close() {
    if (!file_.is_open()) {
        return;
    }

    flush();

    file_.close();

    if (file_.fail()) {
        throw std::runtime_error(
            "Failed to close CSV file."
        );
    }
}

bool CsvLogger::is_open() const {
    return file_.is_open();
}

std::uint64_t CsvLogger::get_record_count() const {
    return record_count_;
}

} // namespace clockskew
