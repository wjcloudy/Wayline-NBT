#!/usr/bin/env python3
"""Verify Gradle actually ran the Android suites requested by the workflow."""
from argparse import ArgumentParser
from pathlib import Path
from xml.etree import ElementTree

MAP_CASES = {
    "MapTest.importNationalUKPack", "UpdateTest.allPublishedBytesAndHeaders",
    "UpdateTest.phoneAcceptsSignedFilesInEitherOrderAndKeepsOldCopyOnError",
    "UpdateTest.updateStagedResendAndRebuildZip",
}


def main():
    parser = ArgumentParser()
    parser.add_argument("--full-maps", action="store_true")
    parser.add_argument("--results", type=Path, default=Path("android-auto/app/build/test-results/testDebugUnitTest"))
    args = parser.parse_args()
    cases, skipped = set(), set()
    for report in args.results.glob("TEST-*.xml"):
        xml = ElementTree.parse(report)
        for tc in xml.iter("testcase"):
            key = tc.attrib["classname"].split(".")[-1]+"."+tc.attrib["name"]
            cases.add(key)
            if tc.find("skipped") is not None:
                skipped.add(key)
            if tc.find("failure") is not None or tc.find("error") is not None:
                raise SystemExit("Failed Android test. See the Gradle report.")
    if not MAP_CASES.issubset(cases):
        raise SystemExit("Missing Android map tests. Check the JUnit reports.")
    if skipped and (args.full_maps or skipped-MAP_CASES):
        raise SystemExit("Unexpected skipped tests. See the Gradle report.")
    print(f"Android tests passed {len(cases-skipped)} of {len(cases)}. Map tests skipped {len(skipped)}.")
    if skipped:
        print("Use Run workflow with regional maps to run the four large-file tests.")


if __name__ == "__main__":
    main()
