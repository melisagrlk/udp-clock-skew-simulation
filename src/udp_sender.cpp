#include <iostream>
#include <fstream>
#include <locale>
#include <iomanip>
#include <string>
#include <cstdint>
#include <chrono>
#include <thread>
#include <stdexcept>
#include <limits>
#include <cmath>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include "serialization.hpp"
#include "virtual_clock.hpp"
#include "jitter_simulator.hpp"

struct SenderConfig {
    std::uint32_t device_id = 1;
    double skew_ppm = 0.0;
    std::int64_t offset_ns = 0;
    std::uint32_t packet_count = 10;
    std::uint32_t interval_ms = 100;
    clockskew::JitterConfig jitter;
    std::string delay_csv_path;
};

std::uint32_t parse_positive_uint32(const std::string& value,
    std::uint32_t maximum, const std::string& name) {
    if (value.empty() || value.find_first_not_of("0123456789") != std::string::npos)
        throw std::invalid_argument("Invalid " + name);
    std::size_t pos = 0;
    const auto parsed = std::stoull(value, &pos);
    if (pos != value.size() || parsed == 0 || parsed > maximum)
        throw std::invalid_argument(name + " is out of range.");
    return static_cast<std::uint32_t>(parsed);
}

std::uint64_t parse_nonnegative(const std::string& value,
    std::uint64_t maximum, const std::string& name) {
    if (value.empty() || value.find_first_not_of("0123456789") != std::string::npos)
        throw std::invalid_argument("Invalid " + name);
    const auto parsed = std::stoull(value);
    if (parsed > maximum) throw std::invalid_argument(name + " is out of range.");
    return parsed;
}

double parse_finite(const std::string& value, const std::string& name) {
    std::size_t pos = 0;
    const double parsed = std::stod(value, &pos);
    if (pos != value.size() || !std::isfinite(parsed))
        throw std::invalid_argument("Invalid " + name);
    return parsed;
}

const char* mode_name(clockskew::JitterMode mode) {
    switch (mode) {
        case clockskew::JitterMode::DISABLED: return "disabled";
        case clockskew::JitterMode::CONSTANT: return "constant";
        case clockskew::JitterMode::UNIFORM: return "uniform";
        case clockskew::JitterMode::NORMAL: return "normal";
    }
    throw std::invalid_argument("Unsupported jitter mode");
}

SenderConfig parse_arguments(int argc, char* argv[]) {
    SenderConfig config;
    if (argc == 1) return config;
    if (argc != 6 && argc != 11 && argc != 12)
        throw std::invalid_argument("Usage: ./build/udp_sender [device_id skew_ppm offset_ns packet_count interval_ms [jitter_mode delay_ns mean_ns stddev_ns seed [delay_csv_path]]]");
    config.device_id = parse_positive_uint32(argv[1],
        std::numeric_limits<std::uint32_t>::max(), "Device ID");
    std::size_t skew_pos = 0, offset_pos = 0;
    const std::string skew_arg = argv[2], offset_arg = argv[3];
    config.skew_ppm = std::stod(skew_arg, &skew_pos);
    config.offset_ns = std::stoll(offset_arg, &offset_pos);
    if (skew_pos != skew_arg.size() || offset_pos != offset_arg.size())
        throw std::invalid_argument("Invalid clock argument.");
    if (!std::isfinite(config.skew_ppm) || config.skew_ppm <= -1000000.0)
        throw std::invalid_argument("Invalid clock skew value.");
    config.packet_count = parse_positive_uint32(argv[4], 100000, "Packet count");
    config.interval_ms = parse_positive_uint32(argv[5], 60000, "Transmission interval");
    if (argc >= 11) {
        using clockskew::JitterMode;
        const std::string mode = argv[6];
        if (mode == "disabled") config.jitter.mode = JitterMode::DISABLED;
        else if (mode == "constant") config.jitter.mode = JitterMode::CONSTANT;
        else if (mode == "uniform") config.jitter.mode = JitterMode::UNIFORM;
        else if (mode == "normal") config.jitter.mode = JitterMode::NORMAL;
        else throw std::invalid_argument("Unsupported jitter mode");
        const auto delay = parse_nonnegative(argv[7], 1000000000ULL, "Delay");
        config.jitter.mean_ns = parse_finite(argv[8], "Mean");
        config.jitter.stddev_ns = parse_finite(argv[9], "Standard deviation");
        config.jitter.seed = static_cast<std::uint32_t>(parse_nonnegative(
            argv[10], std::numeric_limits<std::uint32_t>::max(), "Seed"));
        if (config.jitter.mode == JitterMode::DISABLED && delay != 0)
            throw std::invalid_argument("Disabled mode requires zero delay");
        if (delay >= static_cast<std::uint64_t>(config.interval_ms) * 1000000ULL)
            throw std::invalid_argument("Delay must be less than transmission interval");
        if (config.jitter.mode == JitterMode::CONSTANT)
            config.jitter.constant_delay_ns = delay;
        else config.jitter.max_delay_ns = delay;
        if (config.jitter.mode == JitterMode::NORMAL &&
            (config.jitter.mean_ns < 0 || config.jitter.mean_ns > 1000000000.0 ||
             config.jitter.stddev_ns <= 0 || config.jitter.stddev_ns > 1000000000.0))
            throw std::invalid_argument("Invalid normal distribution parameters");
    }
    if (argc == 12) {
        config.delay_csv_path = argv[11];
        if (config.delay_csv_path.empty())
            throw std::invalid_argument("Empty delay CSV path");
    }
    return config;
}

int main(int argc, char* argv[]) {
    int sockfd = -1;
    try {
        const SenderConfig config = parse_arguments(argc, argv);
        clockskew::VirtualClock virtual_clock(config.skew_ppm, config.offset_ns);
        clockskew::JitterSimulator jitter_simulator(config.jitter);
        sockfd = socket(AF_INET, SOCK_DGRAM, 0);
        if (sockfd < 0) throw std::runtime_error("Socket creation failed.");
        sockaddr_in server_address{};
        server_address.sin_family = AF_INET;
        server_address.sin_port = htons(9000);
        server_address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        std::ofstream delay_csv;
        std::uint32_t delay_records = 0;
        if (!config.delay_csv_path.empty()) {
            delay_csv.imbue(std::locale::classic());
            delay_csv.open(config.delay_csv_path, std::ios::out | std::ios::trunc);
            if (!delay_csv) throw std::runtime_error("Could not open delay CSV: " + config.delay_csv_path);
            delay_csv << "device_id,sequence_number,sender_timestamp_ns,requested_delay_ns,actual_delay_ns,wait_error_ns,send_success\n";
            delay_csv.flush();
            if (!delay_csv) throw std::runtime_error("Delay CSV header write failed");
        }
        std::cout << "UDP Sender Configuration\n========================\n";
        std::cout << "Device ID: " << config.device_id << '\n';
        std::cout << "Clock skew: " << config.skew_ppm << " ppm\n";
        std::cout << "Clock offset: " << config.offset_ns << " ns\n";
        std::cout << "Clock rate: " << std::fixed << std::setprecision(9)
                  << virtual_clock.get_clock_rate() << '\n';
        std::cout << "Packet count: " << config.packet_count << '\n';
        std::cout << "Transmission interval: " << config.interval_ms << " ms\n";
        std::cout << "Jitter mode: " << mode_name(config.jitter.mode) << '\n';
        std::cout << "Maximum delay: " << config.jitter.max_delay_ns << " ns\n";
        std::cout << "Constant delay: " << config.jitter.constant_delay_ns << " ns\n";
        std::cout << "Normal mean: " << config.jitter.mean_ns << " ns\n";
        std::cout << "Normal standard deviation: " << config.jitter.stddev_ns << " ns\n";
        std::cout << "Seed: " << config.jitter.seed << '\n';
        std::cout << "Jitter simulator: "
                  << (jitter_simulator.is_enabled() ? "Enabled" : "Disabled") << '\n';
        std::cout << "Artificial wait: Applied for positive requested delays\n";
        std::cout << "Delay CSV: " << (config.delay_csv_path.empty() ? "Disabled" : config.delay_csv_path) << '\n';
        std::cout << "Destination: 127.0.0.1:9000\n\nStarting transmission...\n";
        using Clock = std::chrono::steady_clock;
        const auto interval = std::chrono::milliseconds(config.interval_ms);
        const auto start_time = Clock::now();
        std::uint32_t successful_packets = 0, failed_packets = 0;
        for (std::uint32_t i = 0; i < config.packet_count; ++i) {
            std::this_thread::sleep_until(start_time + interval * i);
            clockskew::ProbePacket packet{};
            packet.device_id = config.device_id;
            packet.sequence_number = i + 1;
            packet.reserved = 0;
            packet.sender_timestamp = virtual_clock.now_ns();
            const std::uint64_t requested_delay_ns = jitter_simulator.next_delay_ns();
            std::uint64_t actual_delay_ns = 0;
            if (requested_delay_ns > 0) {
                const auto wait_start = Clock::now();
                std::this_thread::sleep_for(
                    std::chrono::nanoseconds(requested_delay_ns));
                const auto wait_end = Clock::now();
                actual_delay_ns = static_cast<std::uint64_t>(
                    std::chrono::duration_cast<std::chrono::nanoseconds>(
                        wait_end - wait_start).count());
            }
            const auto wait_error_ns = static_cast<std::int64_t>(actual_delay_ns)
                - static_cast<std::int64_t>(requested_delay_ns);
            const clockskew::ProbeBuffer buffer = clockskew::serialize(packet);
            const ssize_t sent_bytes = sendto(sockfd, buffer.data(), buffer.size(), 0,
                reinterpret_cast<const sockaddr*>(&server_address), sizeof(server_address));
            const bool send_success = sent_bytes >= 0 && static_cast<std::size_t>(sent_bytes) == buffer.size();
            if (delay_csv.is_open()) {
                delay_csv << packet.device_id << ',' << packet.sequence_number << ','
                          << packet.sender_timestamp << ',' << requested_delay_ns << ','
                          << actual_delay_ns << ',' << wait_error_ns << ','
                          << (send_success ? 1 : 0) << '\n';
                if (!delay_csv) throw std::runtime_error("Delay CSV record write failed");
                ++delay_records;
            }
            if (!send_success) {
                ++failed_packets;
                std::cerr << "Transmission failed. Sequence: " << packet.sequence_number << '\n';
                continue;
            }
            ++successful_packets;
            std::cout << "Device: " << packet.device_id << " | Seq: " << packet.sequence_number
                      << " | Timestamp: " << packet.sender_timestamp << " ns | Bytes: " << sent_bytes
                      << " | Requested delay: " << requested_delay_ns << " ns"
                      << " | Actual delay: " << actual_delay_ns << " ns"
                      << " | Wait error: " << wait_error_ns << " ns\n";
        }
        const auto end_time = Clock::now();
        const double elapsed_seconds = std::chrono::duration<double>(end_time - start_time).count();
        std::cout << "\nTransmission Summary\n====================\n";
        std::cout << "Device ID: " << config.device_id << '\n';
        std::cout << "Attempted packets: " << config.packet_count << '\n';
        std::cout << "Successful sends: " << successful_packets << '\n';
        std::cout << "Failed sends: " << failed_packets << '\n';
        std::cout << "Elapsed time: " << std::setprecision(6) << elapsed_seconds << " seconds\n";
        if (delay_csv.is_open()) {
            delay_csv.flush();
            if (!delay_csv) throw std::runtime_error("Delay CSV flush failed");
            delay_csv.close();
            if (delay_csv.fail()) throw std::runtime_error("Delay CSV close failed");
            std::cout << "Delay CSV records: " << delay_records << '\n';
            std::cout << "Delay CSV closed successfully\n";
        }
        close(sockfd);
        sockfd = -1;
        return failed_packets == 0 ? 0 : 1;
    } catch (const std::exception& error) {
        if (sockfd >= 0) close(sockfd);
        std::cerr << "Error: " << error.what() << '\n';
        return 1;
    }
}
