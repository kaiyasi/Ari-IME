#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Generate Ari's compact character model from Project Key v0.13.0 chars.bin."""

import argparse
import heapq
import math
import mmap
import struct

RECORD = struct.Struct("<Qf")
MASK = (1 << 21) - 1


def tables(source):
    if source[:8] != b"PKCH0001":
        raise ValueError("Expected a PKCH0001 model")
    offset = 8
    for _ in range(5):
        count, = struct.unpack_from("<I", source, offset)
        offset += 4
        end = offset + count * RECORD.size
        if end > len(source):
            raise ValueError("Truncated model")
        yield RECORD.iter_unpack(source[offset:end])
        offset = end
    if offset != len(source):
        raise ValueError("Unexpected data after model")


def han(code):
    return 0x3400 <= code <= 0x9FFF or 0xF900 <= code <= 0xFAFF


def encode(key, probability, length):
    packed = 0
    for shift in range(length - 1, -1, -1):
        packed = (packed << 16) | ((key >> (21 * shift)) & MASK)
    cost = min(4095, max(1, round(-math.log(probability) * 128)))
    return (packed << 16) | cost


def write_table(out, rows):
    rows = sorted(rows)
    out.write(struct.pack("<I", len(rows)))
    for row in rows:
        out.write(struct.pack("<Q", row))


def generate(source, out):
    unigrams, bigram_contexts, bigrams, trigram_contexts, trigrams = tables(source)
    uni = {key: value for key, value in unigrams if han(key)}
    backoff2 = dict(bigram_contexts)
    backoff3 = dict(trigram_contexts)
    bi = {key: value for key, value in bigrams
          if han(key >> 21) and han(key & MASK)}

    def probability2(key):
        first, second = key >> 21, key & MASK
        return bi.get(key, 0) + backoff2.get(first, 1) * uni[second]

    pairs = heapq.nlargest(140_000, bi, key=lambda key: uni[key >> 21] * bi[key])
    triples = heapq.nlargest(
        250_000,
        ((key, value) for key, value in trigrams
         if han(key >> 42) and han((key >> 21) & MASK) and han(key & MASK)),
        key=lambda item: (uni[item[0] >> 42] * probability2(item[0] >> 21)
                          * item[1]),
    )
    out.write(b"ARICXT01")
    write_table(out, (encode(key, value, 1) for key, value in uni.items()))
    write_table(out, (encode(key, probability2(key), 2) for key in pairs))
    write_table(out, (
        encode(key, value + backoff3[key >> 21] * probability2(key & ((1 << 42) - 1)), 3)
        for key, value in triples
    ))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("model")
    parser.add_argument("output")
    args = parser.parse_args()
    with open(args.model, "rb") as original, open(args.output, "wb") as out:
        with mmap.mmap(original.fileno(), 0, access=mmap.ACCESS_READ) as source:
            generate(source, out)


if __name__ == "__main__":
    main()
