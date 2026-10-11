#!/usr/bin/env python3
"""Validate run_all_tests.sh output and write an aggregate JUnit report."""
from pathlib import Path
import re
import sys
import xml.etree.ElementTree as ET


log_path = Path(sys.argv[1])
report_path = Path(sys.argv[2])
status = int(sys.argv[3])
text = log_path.read_text(errors="replace")

fields = {}
for label in ("Tests run", "Passed", "Failed", "Crashed"):
    matches = re.findall(rf"^# {re.escape(label)}:\s+(\d+)\s*$", text, re.MULTILINE)
    if len(matches) != 1:
        raise SystemExit(f"ERROR: expected one {label!r} summary in {log_path}")
    fields[label] = int(matches[0])

total = fields["Tests run"]
if total == 0:
    raise SystemExit("ERROR: run_all_tests.sh discovered zero tests")
if fields["Passed"] + fields["Failed"] + fields["Crashed"] != total:
    raise SystemExit("ERROR: inconsistent run_all_tests.sh summary")

failed = status != 0 or fields["Failed"] != 0 or fields["Crashed"] != 0
suite = ET.Element(
    "testsuite",
    name="PurC run_all_tests.sh",
    tests="1",
    failures="1" if failed else "0",
)
case = ET.SubElement(suite, "testcase", classname="purc.aggregate", name="run_all_tests.sh")
output = ET.SubElement(case, "system-out")
output.text = (
    f"Programs: {total}; passed: {fields['Passed']}; "
    f"failed: {fields['Failed']}; crashed: {fields['Crashed']}. "
    f"Full output: {log_path.name}"
)
if failed:
    failure = ET.SubElement(case, "failure", message=f"run_all_tests.sh exited with {status}")
    failure.text = output.text

report_path.parent.mkdir(parents=True, exist_ok=True)
ET.ElementTree(suite).write(report_path, encoding="utf-8", xml_declaration=True)
print(output.text)
raise SystemExit(1 if failed else 0)
