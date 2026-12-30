#!/usr/bin/python
"""
Copyright (c) Contributors to the Open 3D Engine Project.
For complete copyright and license terms please see the LICENSE at the root of this distribution.

SPDX-License-Identifier: Apache-2.0 OR MIT
"""
import sys

sys.path.append("..")
import testfuncs

result = 0
resultFailed = 0


def doTests(compiler, silent, azdxcpath):
    global result, resultFailed
    marker = '[[vk::ext_decorate_string(5635, "__azsl$precise")]] '
    for platform in ("vk", "mt", "dx"):
        hlsl, ok = testfuncs.buildAndGet("precise-position.azsl", compiler, silent, ["--namespace", platform])
        if not ok:
            resultFailed += 1
            return
        text = hlsl.decode("utf-8")
        if platform == "dx":
            ok = marker not in text
        else:
            ok = testfuncs.verifyAllPredicates([
                lambda: marker + "precise float4 DirectVS" in text,
                lambda: marker + "precise float4 IndexedVS" in text,
                lambda: marker + "out precise float4 result" in text,
                lambda: marker + "inout precise float4 value" in text,
                lambda: marker + "precise float4 position" in text,
                lambda: marker + "precise float4 value;" in text,
                lambda: marker + "precise ::" not in text,
            ], text, silent)
        if not ok:
            resultFailed += 1
            return

    document, ok = testfuncs.buildAndGetJson("precise-position.azsl", compiler, silent, ["--ia"])
    if ok:
        entries = {entry["entry"]: entry for entry in document["inputLayouts"]}
        ok = testfuncs.verifyAllPredicates([
            lambda: [s["semanticName"] for s in entries["OutputVS"]["streams"]] == ["POSITION"],
            lambda: len(entries["PlainPS"]["streams"]) == 2,
            lambda: "ReadPadded" not in entries,
            lambda: "NestedPS" not in entries and "StreamGS" not in entries,
            lambda: entries["DirectVS"]["streams"][0]["semanticName"] == "POSITION",
        ], document, silent)
    if ok:
        document, ok = testfuncs.buildAndGetJson("precise-position.azsl", compiler, silent, ["--om"])
    if ok:
        outputs = {entry["entry"]: entry["renderTargets"] for entry in document["outputLayouts"]}
        ok = testfuncs.verifyAllPredicates([
            lambda: [s["semanticName"] for s in outputs["OutputPS"]] == ["SV_Target"],
            lambda: [(s["semanticName"], s["semanticIndex"]) for s in outputs["NestedOutputPS"]] == [("SV_Target", 0), ("SV_Target", 1)],
            lambda: outputs["DiscardPS"] == [],
            lambda: [s["semanticIndex"] for s in outputs["PaddedPS"]] == [0, 1],
            lambda: "MakeValue" not in outputs,
            lambda: "OverrideVS" not in outputs,
        ], document, silent)
    if ok:
        result += 1
    else:
        resultFailed += 1
