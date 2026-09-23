#include "century_protocol.h"

#include <cassert>
#include <cctype>
#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

std::vector<uint8_t> fromHex(std::string text)
{
    std::string hex;
    for (char c : text) if (c != '-' && !std::isspace(static_cast<unsigned char>(c))) hex += c;
    assert(hex.size() % 2 == 0);
    std::vector<uint8_t> result;
    for (size_t i = 0; i < hex.size(); i += 2)
        result.push_back(static_cast<uint8_t>(std::stoul(hex.substr(i, 2), nullptr, 16)));
    return result;
}

int main()
{
    // Genuine normal response from capture record 876 (13.530 V).
    const auto frame = fromHex(
        "7E-00-FF-32-31-37-01-00-00-00-00-00-00-00-00-DA-34-00-00-00-00-00-00-00-00-00-00-00-00-00-00-27-00-63-52-03-04-3B-0D-00-3A-0D-00-39-0D-00-31-0D-00-18-18-18-18-D0-80");
    assert(frame.size() == Century::kLiveFrameSize);
    Century::LiveReading reading;
    reading.voltage = -1;
    assert(Century::crc16(Century::kLiveRequest, 6) == 0x88ab);
    assert(Century::decodeLive(frame.data(), frame.size(), reading));
    assert(std::fabs(reading.voltage - 13.530f) < 0.0001f);
    assert(reading.currentA == 0);
    // App screen displayed exactly 13.21 V and -15.328 A during the load test.
    const auto loaded = fromHex(
        "7e00ff3231370100010300000000009a3320c4ffff00000000000000000000270062520304de0c00eb0c00ec0c00e80c0016161616250f");
    assert(Century::decodeLive(loaded.data(), loaded.size(), reading));
    assert(std::fabs(reading.voltage - 13.21f) < 0.0001f);
    assert(std::fabs(reading.currentA + 15.328f) < 0.0001f);
    assert(reading.temperatureValid && reading.temperatureC == 22);
    assert(reading.socValid && reading.soc == 98); // Basic Info screenshot, not 2A19's constant 100.
    auto positive = loaded;
    positive[17] = 0xe8; positive[18] = 0x03; positive[19] = 0; positive[20] = 0;
    const uint16_t positiveCrc = Century::crc16(positive.data(), 53);
    positive[53] = positiveCrc & 0xff; positive[54] = positiveCrc >> 8;
    assert(Century::decodeLive(positive.data(), positive.size(), reading));
    assert(std::fabs(reading.currentA - 1.0f) < 0.0001f);
    auto disagreement = loaded;
    disagreement[50] = 23;
    uint16_t check = Century::crc16(disagreement.data(), 53);
    disagreement[53] = check & 0xff; disagreement[54] = check >> 8;
    assert(Century::decodeLive(disagreement.data(), disagreement.size(), reading));
    assert(!reading.temperatureValid);
    assert(std::fabs(reading.currentA + 15.328f) < 0.0001f);
    // Do not guess signed/offset encoding for below-zero temperatures.
    for (size_t i = 49; i <= 52; ++i) disagreement[i] = 0xff;
    check = Century::crc16(disagreement.data(), 53);
    disagreement[53] = check & 0xff; disagreement[54] = check >> 8;
    assert(Century::decodeLive(disagreement.data(), disagreement.size(), reading));
    assert(!reading.temperatureValid);
    for (size_t n = 0; n < frame.size(); ++n)
    {
        reading.voltage = -1;
        assert(!Century::decodeLive(frame.data(), n, reading));
        assert(reading.voltage == -1);
        auto damaged = frame;
        damaged[n] ^= 1;
        assert(!Century::decodeLive(damaged.data(), damaged.size(), reading));
        assert(reading.voltage == -1);
    }
    assert(!Century::decodeLive(nullptr, 55, reading));
    auto oversized = frame;
    oversized.push_back(0);
    assert(!Century::decodeLive(oversized.data(), oversized.size(), reading));

    // Every possible notification split, noise, damaged frames and coalescing.
    for (size_t split = 0; split < frame.size(); ++split)
    {
        Century::StreamDecoder stream;
        assert(stream.feed(frame.data(), split, reading) == 0);
        assert(stream.feed(frame.data() + split, frame.size() - split, reading) == 1);
        assert(std::fabs(reading.voltage - 13.530f) < 0.0001f);
    }
    Century::StreamDecoder stream;
    std::vector<uint8_t> noise(10000, 0x7e);
    assert(stream.feed(noise.data(), noise.size(), reading) == 0);
    auto damaged = frame;
    damaged[20] ^= 1;
    assert(stream.feed(damaged.data(), damaged.size(), reading) == 0);
    auto doubled = frame;
    doubled.insert(doubled.end(), frame.begin(), frame.end());
    assert(stream.feed(doubled.data(), doubled.size(), reading) == 2);
    stream.reset();
    assert(stream.feed(frame.data(), 20, reading) == 0);
    stream.reset(); // Disconnect/timeout must discard an incomplete response.
    assert(stream.feed(frame.data() + 20, frame.size() - 20, reading) == 0);
    assert(stream.feed(frame.data(), frame.size(), reading) == 1);
    stream.reset();
    // First captured response omitted the first three bytes; reject it.
    assert(stream.feed(frame.data() + 3, frame.size() - 3, reading) == 0);

    for (uint8_t soc : {0, 100, 101})
    {
        auto sample = loaded;
        sample[33] = soc;
        const uint16_t crc = Century::crc16(sample.data(), 53);
        sample[53] = crc & 0xff; sample[54] = crc >> 8;
        assert(Century::decodeLive(sample.data(), sample.size(), reading));
        assert(reading.socValid == (soc <= 100));
        if (reading.socValid) assert(reading.soc == soc);
        assert(std::fabs(reading.currentA + 15.328f) < 0.0001f);
    }
    assert(Century::fresh(true, 0, 4999, 5000));
    assert(!Century::fresh(true, 0, 5000, 5000));
    assert(!Century::fresh(false, 100, 100, 5000));
    assert(Century::fresh(true, 0xfffffff0u, 0x10, 100));
    assert(!Century::fresh(true, 0xfffffff0u, 0x100, 100));

    std::ifstream capture("tests/fixtures/century_voltage_frames.hex");
    assert(capture.is_open());
    std::string line;
    size_t count = 0;
    while (std::getline(capture, line))
    {
        if (line.empty() || line[0] == '#') continue;
        const auto bytes = fromHex(line);
        assert(Century::decodeLive(bytes.data(), bytes.size(), reading));
        assert(reading.voltage >= 13.509f && reading.voltage <= 13.531f);
        stream.reset();
        size_t decoded = 0;
        for (const uint8_t byte : bytes) decoded += stream.feed(&byte, 1, reading);
        assert(decoded == 1);
        ++count;
    }
    assert(count == 74);
    std::ifstream loadCapture("tests/fixtures/century_load_samples.txt");
    assert(loadCapture.is_open());
    size_t loadCount = 0;
    while (std::getline(loadCapture, line))
    {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream fields(line);
        float expectedVoltage, expectedCurrent;
        unsigned expectedTemperature;
        std::string hex;
        assert(fields >> expectedVoltage >> expectedCurrent >> expectedTemperature >> hex);
        const auto bytes = fromHex(hex);
        assert(Century::decodeLive(bytes.data(), bytes.size(), reading));
        assert(std::fabs(reading.voltage - expectedVoltage) < 0.0001f);
        assert(std::fabs(reading.currentA - expectedCurrent) < 0.0001f);
        assert(reading.temperatureValid && reading.temperatureC == expectedTemperature);
        stream.reset();
        size_t decoded = 0;
        for (const uint8_t byte : bytes) decoded += stream.feed(&byte, 1, reading);
        assert(decoded == 1);
        assert(std::fabs(reading.currentA - expectedCurrent) < 0.0001f);
        assert(reading.temperatureValid && reading.temperatureC == expectedTemperature);
        ++loadCount;
    }
    assert(loadCount == 5);
    std::ifstream socCapture("tests/fixtures/century_soc_samples.txt");
    assert(socCapture.is_open());
    size_t socCount = 0;
    while (std::getline(socCapture, line))
    {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream fields(line);
        unsigned expectedSoc;
        std::string hex;
        assert(fields >> expectedSoc >> hex);
        const auto bytes = fromHex(hex);
        assert(Century::decodeLive(bytes.data(), bytes.size(), reading));
        assert(reading.socValid && reading.soc == expectedSoc);
        ++socCount;
    }
    assert(socCount == 3);
    std::cout << "Century protocol tests passed; replayed " << count
              << " original replies, " << loadCount << " app-verified load samples and "
              << socCount << " SOC samples.\n";
}
