#include "../src/core/obd_dtc.h"
#include "../src/core/diagnostic_trace.h"
#include "../shared/display_control.h"
#include <cassert>
#include <algorithm>
#include <cstring>
#include <iostream>
#include <vector>

using namespace ObdDtc;
struct Sent { uint32_t id; std::vector<uint8_t> data; };
struct Wire {
    std::vector<Sent> frames;
    bool fail = false;
    static bool send(void* context, uint32_t id, const uint8_t* data, size_t length) {
        auto& wire = *static_cast<Wire*>(context);
        wire.frames.push_back({id, std::vector<uint8_t>(data, data + length)});
        return !wire.fail;
    }
};
void sf(Reader& reader, Wire& wire, uint32_t id, std::initializer_list<uint8_t> payload, uint32_t now) {
    uint8_t frame[8] = {};
    assert(payload.size() <= 7);
    frame[0] = static_cast<uint8_t>(payload.size());
    std::copy(payload.begin(), payload.end(), frame + 1);
    reader.onFrame(id, frame, sizeof(frame), now, Wire::send, &wire);
}
void start(Reader& reader, Wire& wire, uint32_t now) {
    assert(reader.start(now));
    reader.tick(now, Wire::send, &wire, false);
    assert(wire.frames.empty());
    reader.tick(now, Wire::send, &wire, true);
    assert(wire.frames.size() == 1 && wire.frames[0].id == 0x7DF && wire.frames[0].data[1] == 3);
}
void parsers() {
    Report out;
    for (auto mode : Modes) {
        const uint8_t data[] = {static_cast<uint8_t>(mode + 0x40), 2, 0x01, 0x33, 0xC2, 0x53};
        assert(parse(mode, data, sizeof(data), out));
        assert(out.count == 2 && out.codes[0] == 0x0133 && out.codes[1] == 0xC253);
        assert(out.rawLength == sizeof(data) && std::memcmp(out.raw, data, sizeof(data)) == 0);
        char code[6]; assert(formatCode(out.codes[1], code, sizeof(code))); assert(std::strcmp(code, "U0253") == 0);
        const uint8_t empty[] = {static_cast<uint8_t>(mode + 0x40), 0, 0, 0};
        assert(parse(mode, empty, sizeof(empty), out) && out.state == State::NoDtcs);
    }
    for (const auto code : {uint16_t(0x0133), uint16_t(0x4123), uint16_t(0x9234), uint16_t(0xFFFF)}) {
        char text[6]; assert(formatCode(code, text, sizeof(text))); assert(std::strlen(text) == 5);
    }
    assert(!formatCode(1, nullptr, 6));
    const uint8_t missing[] = {0x43, 2, 0x01, 0x33};
    assert(!parse(3, missing, sizeof(missing), out) && out.count == 0);
    const uint8_t zeroCode[] = {0x43, 1, 0, 0};
    assert(!parse(3, zeroCode, sizeof(zeroCode), out));
    const uint8_t garbage[] = {0x43, 0, 0x12};
    assert(!parse(3, garbage, sizeof(garbage), out));
    assert(!parse(7, missing, sizeof(missing), out));
    assert(!parse(4, missing, sizeof(missing), out));
    assert(!parse(3, nullptr, 0, out));
    uint8_t largest[256] = {0x43, 127};
    for (size_t i = 0; i < 127; ++i) largest[3 + i * 2] = static_cast<uint8_t>(i + 1);
    assert(parse(3, largest, sizeof(largest), out) && out.count == 127);
    uint8_t oversize[258] = {0x43, 128};
    assert(!parse(3, oversize, sizeof(oversize), out) && out.state == State::Overflow);
    assert(unsupported(0x11) && unsupported(0x12) && unsupported(0x31));
    assert(!unsupported(0x22) && !unsupported(0x7F));
    assert(std::strcmp(negativeResponseName(0x78), "responsePending") == 0);
    assert(std::strcmp(negativeResponseName(0xEE), "unknownNegativeResponse") == 0);
}
void transports() {
    IsoTpReassembler iso;
    using R = IsoTpReassembler::Result;
    uint8_t invalid[9] = {1, 0x43};
    assert(iso.ingest(0x7E8, invalid, 9, 0) == R::Error);
    uint8_t tiny[8] = {0x10, 7, 0x43};
    assert(iso.ingest(0x7E8, tiny, 8, 0) == R::Error);
    uint8_t huge[8] = {0x11, 1, 0x43};
    assert(iso.ingest(0x7E8, huge, 8, 0) == R::Overflow);
    uint8_t first[8] = {0x10, 200, 0x43, 99, 1, 2, 3, 4};
    assert(iso.ingest(0x7E8, first, 7, 0) == R::Error);
    assert(iso.ingest(0x7E8, first, 8, 0) == R::Started);
    uint8_t single[8] = {2, 0x43, 0};
    assert(iso.ingest(0x7E9, single, 8, 1) == R::Ignored && iso.active());
    uint8_t cf[8] = {0x21, 5, 6, 7, 8, 9, 10, 11};
    assert(iso.ingest(0x7E8, cf, 7, 2) == R::Error);
    assert(iso.ingest(0x7E8, first, 8, 3) == R::Started);
    cf[0] = 0x22;
    assert(iso.ingest(0x7E8, cf, 8, 4) == R::Error);
    assert(iso.ingest(0x7E8, first, 8, 5) == R::Started);
    assert(iso.ingest(0x7E8, single, 8, 6) == R::Error);
    assert(iso.ingest(0x7E8, first, 8, 10) == R::Started);
    for (unsigned n = 1; n <= 28; ++n) {
        cf[0] = static_cast<uint8_t>(0x20 | (n & 15));
        assert(iso.ingest(0x7E8, cf, 8, 10 + n) == (n == 28 ? R::Complete : R::Continued));
    }
    assert(iso.payloadLength() == 200 && !iso.active());
    assert(iso.ingest(0x7E8, first, 8, 0xFFFFFFF0U) == R::Started);
    assert(!iso.expire(0x10U, 350));
    assert(iso.expire(0x200U, 350) && !iso.active());
}
void concurrentEcus() {
    Reader reader; Wire wire; start(reader, wire, 100);
    assert(!reader.start(100));
    const uint8_t pcm[8] = {0x10, 10, 0x43, 4, 1, 0x33, 2, 0x18};
    const uint8_t tcm[8] = {0x10, 8, 0x43, 3, 7, 0x10, 7, 0x11};
    assert(reader.onFrame(0x7E8, pcm, 8, 110, Wire::send, &wire));
    assert(reader.onFrame(0x7E9, tcm, 8, 111, Wire::send, &wire));
    assert(wire.frames[1].id == 0x7E0 && wire.frames[2].id == 0x7E1);
    assert(wire.frames[1].data[0] == 0x30 && wire.frames[1].data[2] == 5);
    const uint8_t pcmCf[8] = {0x21, 0xC2, 0x53, 0x01, 0x01};
    const uint8_t tcmCf[8] = {0x21, 7, 0x12};
    reader.onFrame(0x7E9, tcmCf, 8, 120, Wire::send, &wire);
    reader.onFrame(0x7E8, pcmCf, 8, 121, Wire::send, &wire);
    assert(reader.report(0, 0).count == 4 && reader.report(0, 0).codes[2] == 0xC253);
    assert(reader.report(1, 0).count == 3 && reader.report(1, 0).codes[2] == 0x0712);
    sf(reader, wire, 0x7EA, {0x7F, 3, 0x11}, 130);
    assert(reader.report(2, 0).state == State::Unsupported);
    sf(reader, wire, 0x7EB, {0x7F, 3, 0x78}, 140);
    sf(reader, wire, 0x7EC, {0x7F, 3, 0x22}, 150);
    sf(reader, wire, 0x7ED, {0x47, 0}, 160); // wrong mode
    sf(reader, wire, 0x7ED, {0x7F, 0x19, 0x11}, 170); // wrong rejected service
    sf(reader, wire, 0x7EB, {0x43, 0}, 300);
    reader.tick(850, Wire::send, &wire, false);
    assert(reader.completedModes() == 1);
    assert(reader.report(3, 0).state == State::NoDtcs);
    assert(reader.report(4, 0).state == State::NegativeResponse);
    assert(reader.report(5, 0).state == State::NoResponse);
    reader.tick(900, Wire::send, &wire, true);
    sf(reader, wire, 0x7E8, {0x43, 0}, 910); // late previous response
    assert(reader.report(0, 1).state == State::Waiting);
    sf(reader, wire, 0x7E8, {0x47, 1, 1, 0x33}, 920);
    reader.tick(1650, Wire::send, &wire, false);
    reader.tick(1700, Wire::send, &wire, true);
    sf(reader, wire, 0x7E8, {0x4A, 0}, 1710);
    reader.tick(2450, Wire::send, &wire, false);
    assert(!reader.active() && reader.completedModes() == 3);
    assert(reader.report(0, 0).count == 4 && reader.report(0, 1).count == 1 && reader.report(0, 2).state == State::NoDtcs);
    assert(reader.report(1, 2).state == State::NoResponse);
    // Exercise the same snapshot builder used by the Autosport, then fragment/reassemble
    // all ECU/category selections through the actual display wire receiver.
    DisplayControl::Context context; context.startedMs=100; context.rpmAvailable=1;
    for(size_t ecu=0;ecu<EcuCount;++ecu) for(size_t mode=0;mode<ModeCount;++mode) {
        DisplayControl::Response response;response.boot=42;response.sequence=1;
        assert(DisplayControl::obdSnapshot(reader,context,ecu*ModeCount+mode,response));
        assert(DisplayControl::validPayload(response) && response.phase==2 && response.completed==3);
        assert(response.modules[ecu].state==uint8_t(reader.report(ecu,mode).state));
        assert(response.modules[ecu].count==reader.report(ecu,mode).count);
        assert(response.rawLength==reader.report(ecu,mode).rawLength);
        assert(std::memcmp(response.raw,reader.report(ecu,mode).raw,response.rawLength)==0);
        DisplayControl::Receiver receiver;uint8_t mac[6]={1,2,3,4,5,6};
        for(uint8_t part=0;part<Telemetry::partsFor<DisplayControl::Response>();++part) {
            const auto frame=Telemetry::frameFor(response,Telemetry::Diagnostics,part);
            assert(receiver.accept(mac,&frame,sizeof(frame),2500)==(part+1==Telemetry::partsFor<DisplayControl::Response>()));
        }
        assert(receiver.fresh(2500) && receiver.packet().module==ecu*ModeCount+mode);
    }
    DisplayControl::Response invalid;
    assert(!DisplayControl::obdSnapshot(reader,context,24,invalid));
    // Inspect every emitted byte stream: requests and flow control only.
    for (const auto& frame : wire.frames) {
        assert(frame.data.size() == 8);
        if (frame.id == 0x7DF) assert(frame.data[0] == 1 && (frame.data[1] == 3 || frame.data[1] == 7 || frame.data[1] == 10));
        else assert(frame.id >= 0x7E0 && frame.id <= 0x7E7 && frame.data[0] == 0x30);
    }
}
void failures() {
    const uint8_t ff[8] = {0x10, 10, 0x43, 4, 1, 0x33, 2, 0x18};
    {
        Reader reader; Wire wire; start(reader, wire, 100);
        reader.onFrame(0x7E8, ff, 8, 110, Wire::send, &wire);
        reader.tick(461, Wire::send, &wire, false);
        assert(reader.report(0, 0).state == State::TransportTimeout);
        reader.cancel(462); assert(!reader.active() && reader.cancelled());
        assert(reader.report(0, 0).state == State::TransportTimeout);
        assert(reader.report(0, 1).state == State::Cancelled);
    }
    {
        Reader reader; Wire wire; start(reader, wire, 100);
        sf(reader, wire, 0x7E8, {0x7F, 3, 0x78}, 110);
        reader.tick(5110, Wire::send, &wire, false);
        assert(reader.report(0, 0).state == State::PendingTimeout);
    }
    {
        Reader reader; Wire wire; start(reader, wire, 100);
        sf(reader, wire, 0x7E8, {0x7F, 3, 0x78}, 110);
        // In production RX is drained before the timer tick; a late reply still expires.
        sf(reader, wire, 0x7E8, {0x43, 0}, 5110);
        assert(reader.report(0, 0).state == State::PendingTimeout);
    }
    {
        Reader reader; Wire wire; start(reader, wire, 100);
        reader.onFrame(0x7E8, ff, 8, 110, Wire::send, &wire);
        const uint8_t late[8] = {0x21, 0xC2, 0x53, 1, 1};
        reader.onFrame(0x7E8, late, 8, 461, Wire::send, &wire);
        assert(reader.report(0, 0).state == State::TransportTimeout);
    }
    {
        Reader reader; Wire wire; start(reader, wire, 100);
        for (uint32_t t : {110U, 4500U, 8500U}) sf(reader, wire, 0x7E8, {0x7F, 3, 0x78}, t);
        reader.tick(10100, Wire::send, &wire, false);
        assert(reader.report(0, 0).state == State::PendingTimeout);
    }
    {
        Reader reader; Wire wire; start(reader, wire, 100);
        const uint8_t large[8] = {0x11, 1, 0x43, 127};
        reader.onFrame(0x7E8, large, 8, 110, Wire::send, &wire);
        assert(reader.report(0, 0).state == State::Overflow);
        assert(wire.frames.back().id == 0x7E0 && wire.frames.back().data[0] == 0x32);
        sf(reader, wire, 0x7E9, {0x43, 2, 1, 0x33}, 120);
        assert(reader.report(1, 0).state == State::Malformed && reader.report(1, 0).rawLength == 4);
    }
    {
        Reader reader; Wire wire; start(reader, wire, 100);
        wire.fail = true;
        reader.onFrame(0x7E8, ff, 8, 110, Wire::send, &wire);
        assert(reader.report(0, 0).state == State::TransmitFailed);
    }
    {
        Reader reader; Wire wire; wire.fail = true; start(reader, wire, 100);
        for (size_t i = 0; i < EcuCount; ++i) assert(reader.report(i, 0).state == State::TransmitFailed);
    }
    {
        Reader reader; Wire wire; start(reader, wire, 0xFFFFFF00U);
        sf(reader, wire, 0x7E8, {0x43, 0}, 0xFFFFFF10U);
        reader.tick(0x200, Wire::send, &wire, false);
        assert(reader.completedModes() == 1 && reader.report(0, 0).state == State::NoDtcs);
    }
    {
        Reader reader; Wire wire; start(reader, wire, 100);
        reader.cancel(110);
        const size_t sent = wire.frames.size();
        reader.onFrame(0x7E8, ff, 8, 120, Wire::send, &wire);
        reader.tick(1000, Wire::send, &wire, true);
        assert(wire.frames.size() == sent);
    }
}
void trace() {
    DiagnosticTrace log;
    uint8_t bytes[8] = {3, 0x19, 2, 0x8F};
    log.add(0, 1, DiagnosticTrace::Direction::Rx, 0x7E8, bytes, 8);
    assert(log.size() == 0);
    log.start(10);
    for (size_t i = 0; i < 520; ++i) log.add(static_cast<uint32_t>(i), 1, DiagnosticTrace::Direction::Tx, 0x7E0, bytes, 8);
    assert(log.size() == 512 && log.dropped() == 8 && log.at(0).sequence == 8 && log.at(511).sequence == 519);
    assert(log.at(0).data[1] == 0x19);
    log.stop(); log.add(600, 1, DiagnosticTrace::Direction::Rx, 1, bytes, 8);
    assert(log.dropped() == 8);
    log.start(700); assert(log.size() == 0 && log.dropped() == 0 && log.generation() == 2);
}
int main() {
    parsers(); transports(); concurrentEcus(); failures(); trace();
    std::cout << "Read-only DTC tests passed: parsers, ISO-TP, interleaved ECUs, modes, failures, cancellation, TX allowlist, trace\n";
}
