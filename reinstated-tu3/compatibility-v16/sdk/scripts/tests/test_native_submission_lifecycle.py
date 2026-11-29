"""Exercise native submission production methods without a Vulkan device.

The harness compiles the current Submit/SubmissionThread/presentation callback
methods verbatim, with fake GPU operations and a real worker thread. It also
uses the production recorder's stream swap and reset methods. Run directly;
set CXX if clang++/g++ is not available on PATH (MSVC environment on Windows).
"""

import argparse
import os
from pathlib import Path
import shutil
import subprocess
import tempfile


SDK = Path(__file__).resolve().parents[2]


def extract(source: str, signature: str) -> str:
    start = source.index(signature)
    opening = source.index("{", start)
    depth = 1
    pos = opening + 1
    while depth:
        if source[pos] == "{":
            depth += 1
        elif source[pos] == "}":
            depth -= 1
        pos += 1
    return source[start:pos]


def run(source_file: Path) -> None:
    source = source_file.read_text(encoding="utf-8")
    recorder_header = (SDK / "include/rex/graphics/vulkan/deferred_command_buffer.h").read_text(
        encoding="utf-8"
    )
    recorder_source = (SDK / "src/graphics/vulkan/deferred_command_buffer.cpp").read_text(
        encoding="utf-8"
    )
    methods = "\n\n".join(
        extract(source, signature)
        for signature in (
            "bool Submitter::Submit()",
            "void Submitter::SubmissionThread()",
            "void Submitter::QueueAfterSubmissions(std::function<void()> fn)",
            "void Submitter::AwaitQueued()",
        )
    )
    harness = Path(__file__).with_name("native_submission_lifecycle_harness.cpp").read_text(
        encoding="utf-8"
    )
    harness = harness.replace(
        "/* PRODUCTION_TAKE_STREAMS */", extract(recorder_header, "void TakeStreams(Streams& streams)")
    ).replace(
        "/* PRODUCTION_METHODS */",
        extract(recorder_source, "void DeferredCommandBuffer::Reset()") + "\n" + methods,
    )
    compiler = os.environ.get("CXX") or shutil.which("clang++") or shutil.which("g++")
    if not compiler:
        raise RuntimeError("Set CXX to a C++17 compiler; on Windows use a VS developer shell")
    with tempfile.TemporaryDirectory(prefix="pdz-native-submission-") as directory:
        temporary = Path(directory)
        cpp = temporary / "native_submission_lifecycle.cpp"
        executable = temporary / ("native_submission_lifecycle.exe" if os.name == "nt" else "native_submission_lifecycle")
        cpp.write_text(harness, encoding="utf-8")
        subprocess.run(
            [compiler, "-std=c++17", "-O1", "-pthread", str(cpp), "-o", str(executable)],
            check=True,
            timeout=120,
        )
        subprocess.run([str(executable)], check=True, timeout=45)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--source", type=Path, default=SDK / "src/graphics/native/submission.cpp",
        help="Optional alternate production source (for pre-fix regression validation)",
    )
    run(parser.parse_args().source)
