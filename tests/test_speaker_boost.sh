#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
sed -n '/^+#pragma once/,$p' patches/hardware*pal/0015-*.patch | sed '/^diff --git/,$d;s/^+//' > "$tmp/PianoSpeakerBoost.h"
cat > "$tmp/Session.h" <<'CPP'
#include <cassert>
#include <cerrno>
#include <cstdint>
#include <cstddef>
#define PAL_INFO(...) ((void)0)
enum { MODULE = 1, PARAM_TKV = 1 };
struct Stream {};
struct pal_param_payload { uint32_t payload_size; uint8_t payload[]; };
struct pal_key_value_pair_t { uint32_t key, value; };
struct pal_key_vector_t { size_t num_tkvs; pal_key_value_pair_t kvp[]; };
struct effect_pal_payload_t { uint32_t isTKV, tag, payloadSize, payload[]; };
struct Session {
    unsigned preset = 0;
    int setTKV(Stream *, int type, effect_pal_payload_t *e) {
        assert(type == MODULE && e->tag == 0xc000046 && e->isTKV == PARAM_TKV);
        auto *v = reinterpret_cast<pal_key_vector_t *>(e->payload);
        assert(e->payloadSize == sizeof(*v) + sizeof(v->kvp[0]));
        assert(v->num_tkvs == 1 && v->kvp[0].key == e->tag);
        preset = v->kvp[0].value;
        return -EIO;
    }
};
CPP
cat > "$tmp/test.cpp" <<'CPP'
#include "PianoSpeakerBoost.h"
int main() {
    Session session;
    Stream stream;
    struct { uint32_t size; uint16_t level; } data = {2, 0};
    const unsigned expected[][4] = {{2,3,7,2},{4,5,9,4}};
    const uint16_t levels[] = {0,16,17,0};
    for (int key=0; key<2; ++key)
        for (int i=0; i<4; ++i) {
            data.level = levels[i];
            assert(pianoSpeakerUpdate(&session,&stream,key,&data) == -EIO);
            assert(session.preset == expected[key][i]);
        }
    assert(pianoSpeakerUpdate(&session,&stream,-1,&data) == -EINVAL);
    assert(pianoSpeakerUpdate(&session,&stream,0,nullptr) == -EINVAL);
    data.size = 1;
    assert(pianoSpeakerUpdate(&session,&stream,0,&data) == -EINVAL);
    assert(pianoSpeakerPreset(&session,&stream,0,42) == -EINVAL);
}
CPP
"${CXX:-c++}" -std=c++17 -Wall -Werror -fsanitize=undefined -fno-sanitize-recover=all "$tmp/test.cpp" -o "$tmp/test"
"$tmp/test"
