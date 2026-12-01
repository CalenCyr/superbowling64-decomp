"""Paths shared by the JP generator scripts (tools/jp/README in docs/building.md, "Regenerating the JP config").

ROOT is the repository (the scripts run from anywhere); OUT, where the intermediate files and the generated config go,
is $JPGEN_OUT or build/jp-gen/. Inputs: rom.z64 and baserom.jp.z64 in ROOT, the US build (build/superbowling.elf,
build/ultralib/K/), the JP ultralib archives (build/jp/ultralib/{I,J}/), superbowling.yaml and symbol_addrs.txt.
"""
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))) + '/'
OUT = os.path.abspath(os.environ.get('JPGEN_OUT', ROOT + 'build/jp-gen')) + '/'
os.makedirs(OUT, exist_ok=True)
sys.path.insert(0, ROOT + 'tools/sigscan')
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
