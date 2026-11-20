/*
** Copyright (C) 2022 FMSoft <https://www.fmsoft.cn>
**
** This file is a part of PurC (short for Purring Cat), an HVML interpreter.
**
** This program is free software: you can redistribute it and/or modify
** it under the terms of the GNU Lesser General Public License as published by
** the Free Software Foundation, either version 3 of the License, or
** (at your option) any later version.
**
** This program is distributed in the hope that it will be useful,
** but WITHOUT ANY WARRANTY; without even the implied warranty of
** MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
** GNU Lesser General Public License for more details.
**
** You should have received a copy of the GNU Lesser General Public License
** along with this program.  If not, see <https://www.gnu.org/licenses/>.
*/


/* Regression coverage for interpreter-driven PURCMC document transfers. */
#include "purc/purc.h"
#include "private/utils.h"
#include "private/interpreter.h"
#include "pcrdr/connect.h"
#include "../helpers.h"
#include <gtest/gtest.h>
#include <string>
#include <vector>
#include <unistd.h>

namespace {
constexpr size_t chunk = PCINTR_RDR_WRITE_CHUNK_SIZE;
struct Packet { std::string operation, data; };
struct Capture {
    std::vector<Packet> packets;
    int (*send)(pcrdr_conn *, pcrdr_msg *);
    pcrdr_msg *(*read)(pcrdr_conn *);
    std::string fail_operation;
    bool transport_failure = false;
    bool reject_response = false;
    bool failed = false;
    bool terminated = false;
};
// Each test owns a single interpreter instance and its headless connection.
Capture *capture;
int condition(purc_cond_k event, void *, void *)
{
    if (capture && event == PURC_COND_COR_TERMINATED)
        capture->terminated = true;
    return 0;
}
ssize_t append_wire(void *context, const void *data, size_t size)
{
    static_cast<std::string *>(context)->append(static_cast<const char *>(data), size);
    return size;
}
void expect_wire(const pcrdr_msg *msg, const std::string &payload)
{
    std::string wire;
    ASSERT_EQ(pcrdr_serialize_message(msg, append_wire, &wire), 0);
    const auto separator = wire.find("\n \n");
    ASSERT_NE(separator, std::string::npos);
    const auto headers = wire.substr(0, separator + 1);
    EXPECT_NE(headers.find("\ndataLen:" + std::to_string(payload.size()) + "\n"),
            std::string::npos);
    EXPECT_EQ(wire.substr(separator + 3), payload);
}
int send_message(pcrdr_conn *conn, pcrdr_msg *msg)
{
    if (msg->type != PCRDR_MSG_TYPE_REQUEST ||
            !purc_variant_is_string(msg->operation))
        return capture->send(conn, msg);
    const char *op = purc_variant_get_string_const(msg->operation);
    if (op && (!strcmp(op, "load") || !strcmp(op, "writeBegin") ||
                !strcmp(op, "writeMore") || !strcmp(op, "writeEnd"))) {
        if (!purc_variant_is_string(msg->data)) {
            ADD_FAILURE() << "Document request payload is not a string";
            return capture->send(conn, msg);
        }
        size_t length = 0;
        const char *data = purc_variant_get_string_const_ex(msg->data, &length);
        if (msg->textLen) length = msg->textLen;
        const std::string payload(data, length);
        expect_wire(msg, payload);
        capture->packets.push_back({op, payload});
        if (capture->fail_operation == op) {
            capture->failed = true;
            if (capture->transport_failure) {
                purc_set_error(PURC_ERROR_BAD_SYSTEM_CALL);
                return -1;
            }
            capture->reject_response = true;
        }
    }
    return capture->send(conn, msg);
}
pcrdr_msg *read_message(pcrdr_conn *conn)
{
    auto *msg = capture->read(conn);
    if (msg && capture->reject_response && msg->type == PCRDR_MSG_TYPE_RESPONSE) {
        msg->retCode = PCRDR_SC_INTERNAL_SERVER_ERROR;
        capture->reject_response = false;
    }
    return msg;
}

std::vector<Packet> transfer(const std::string &body,
        const std::string &fail = "", bool transport_failure = false)
{
    char logfile[] = "/tmp/purc-write-end-XXXXXX";
    int fd = mkstemp(logfile);
    EXPECT_GE(fd, 0);
    if (fd < 0) return {};
    close(fd);
    std::string uri = std::string("file://") + logfile;
    std::vector<Packet> packets;
    {
        purc_instance_extra_info info = {};
        info.renderer_comm = PURC_RDRCOMM_HEADLESS;
        info.renderer_uri = uri.c_str();
        info.workspace_name = "main";
        unsigned modules = (PURC_MODULE_HVML | PURC_MODULE_PCRDR) & ~PURC_HAVE_FETCHER;
        PurCInstance instance(modules, "cn.fmsoft.purc.test", "write_end", &info);
        EXPECT_TRUE(instance);
        if (instance) {
            auto *conn = purc_get_conn_to_renderer();
            EXPECT_NE(conn, nullptr);
            if (!conn) {
                unlink(logfile);
                return {};
            }
            Capture state = {};
            state.send = conn->send_message;
            state.read = conn->read_message;
            state.fail_operation = fail;
            state.transport_failure = transport_failure;
            capture = &state;
            conn->send_message = send_message;
            conn->read_message = read_message;
            std::string hvml = "<!DOCTYPE hvml><hvml target=\"html\"><head></head>"
                "<body><div id=\"payload\">" + body + "</div></body></hvml>";
            auto vdom = purc_load_hvml_from_string(hvml.c_str());
            EXPECT_NE(vdom, nullptr);
            if (vdom) {
                auto co = purc_schedule_vdom(vdom, 0, PURC_VARIANT_INVALID,
                    PCRDR_PAGE_TYPE_PLAINWIN, "main", nullptr, "page", nullptr,
                    nullptr, nullptr);
                EXPECT_NE(co, nullptr);
                if (co) purc_run(condition);
            }
            conn->send_message = state.send;
            conn->read_message = state.read;
            packets = state.packets;
            if (!fail.empty()) EXPECT_TRUE(state.failed);
            if (transport_failure) EXPECT_TRUE(state.terminated);
            capture = nullptr;
        }
    }
    unlink(logfile);
    return packets;
}
size_t size_of(const std::vector<Packet> &packets)
{
    size_t size = 0;
    for (const auto &packet : packets) size += packet.data.size();
    return size;
}
void body_for(size_t total, const std::string &unit, std::string &body)
{
    // Calibrate against real serialization (doctype, handles and wrappers),
    // rather than assuming the HVML input length is the transmitted length.
    auto calibration = transfer("X");
    ASSERT_FALSE(calibration.empty());
    const size_t serialized_size = size_of(calibration);
    ASSERT_GT(serialized_size, 0u);
    const size_t overhead = serialized_size - 1;
    ASSERT_GT(total, overhead);
    ASSERT_FALSE(unit.empty());
    body.clear();
    while (body.size() + unit.size() <= total - overhead) body += unit;
    body.append(total - overhead - body.size(), 'X');
}
void expect_complete(size_t total, const std::string &unit)
{
    std::string body;
    ASSERT_NO_FATAL_FAILURE(body_for(total, unit, body));
    auto packets = transfer(body);
    ASSERT_FALSE(packets.empty());
    EXPECT_EQ(size_of(packets), total);
    std::string joined;
    size_t ends = 0;
    for (const auto &packet : packets) {
        EXPECT_LE(packet.data.size(), chunk);
        EXPECT_TRUE(pcutils_string_check_utf8_len(packet.data.c_str(), packet.data.size(), nullptr, nullptr));
        joined += packet.data;
        if (packet.operation == "writeEnd") ++ends;
    }
    EXPECT_NE(joined.find(body), std::string::npos);
    if (total <= chunk) {
        ASSERT_EQ(packets.size(), 1u);
        EXPECT_EQ(packets.front().operation, "load");
        EXPECT_EQ(ends, 0u);
    } else {
        EXPECT_EQ(packets.front().operation, "writeBegin");
        EXPECT_EQ(packets.back().operation, "writeEnd");
        EXPECT_EQ(ends, 1u);
        for (size_t i = 1; i + 1 < packets.size(); ++i)
            EXPECT_EQ(packets[i].operation, "writeMore");
    }
}
}

TEST(renderer_write_end, ascii_boundaries)
{
    for (size_t total : {chunk-1, chunk, chunk+1, 2*chunk-1, 2*chunk,
            2*chunk+1, 3*chunk, 4*chunk+1}) {
        SCOPED_TRACE(total);
        ASSERT_NO_FATAL_FAILURE(expect_complete(total, "X"));
    }
}
TEST(renderer_write_end, utf8_boundaries)
{
    for (const std::string unit : {"é", "中", "😀", "é中😀"})
        for (size_t total : {2*chunk-1, 2*chunk, 2*chunk+1, 30717ul, 4*chunk}) {
            SCOPED_TRACE(unit + ":" + std::to_string(total));
            ASSERT_NO_FATAL_FAILURE(expect_complete(total, unit));
        }
}
TEST(renderer_write_end, failed_response_stops_transfer)
{
    for (const std::string op : {"writeBegin", "writeMore", "writeEnd"}) {
        SCOPED_TRACE(op);
        std::string body;
        ASSERT_NO_FATAL_FAILURE(body_for(3*chunk+1, "X", body));
        auto packets = transfer(body, op);
        ASSERT_FALSE(packets.empty());
        EXPECT_EQ(packets.back().operation, op);
    }
}
TEST(renderer_write_end, failed_send_stops_transfer)
{
    for (const std::string op : {"writeBegin", "writeMore", "writeEnd"}) {
        SCOPED_TRACE(op);
        std::string body;
        ASSERT_NO_FATAL_FAILURE(body_for(3*chunk+1, "X", body));
        auto packets = transfer(body, op, true);
        ASSERT_FALSE(packets.empty());
        EXPECT_EQ(packets.back().operation, op);
    }
}
