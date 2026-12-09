"""Compare real BXML files with the existing Python reader, through the C ABI.

Inputs remain untouched; the library performs all conversions in memory.
Reports only filenames/counts/failures, not asset contents. No game code runs.
"""
import argparse
import collections
import ctypes
import hashlib
import importlib.util
import json
import math
from pathlib import Path
import random
import struct
import xml.etree.ElementTree as ET

def wire_values(data):
    """Independent raw value inventory, retaining tags/float bits/legacy bytes."""
    pos = 12
    def var():
        nonlocal pos
        result = shift = 0
        while True:
            b = data[pos]; pos += 1; result |= (b & 127) << shift
            if b < 128: return result
            shift += 7
    def string():
        nonlocal pos
        end = data.index(0, pos); s = data[pos:end]; pos = end + 1; return s
    tags = [string() for _ in range(var())]
    names = [string() for _ in range(var())]
    pos += 8
    nodes = [(tags[var()], var()) for _ in range(var())]
    def value():
        nonlocal pos
        tag = data[pos]; pos += 1
        if tag == 1: return tag, string()
        if tag == 6:
            count = struct.unpack_from('<I', data, pos)[0] * 4; pos += 4
        else: count = {0:0, 2:4, 3:1, 4:4, 5:4, 7:8, 8:8}[tag]
        result = data[pos:pos+count]; pos += count; return tag, result
    result = []
    for name, children in nodes:
        attrs = [(names[var()], value()) for _ in range(var())]
        result.append((name, children, attrs, value()))
    assert pos == len(data)
    return result

def comparable(value):
    if isinstance(value, float) and math.isnan(value): return ('NaN',)
    if isinstance(value, list): return [comparable(v) for v in value]
    if isinstance(value, dict): return {k: comparable(v) for k,v in value.items()}
    return value

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--library', type=Path, required=True)
    parser.add_argument('--reference', type=Path, required=True)
    parser.add_argument('--resources', type=Path, required=True)
    parser.add_argument('--samples', type=int, default=500)
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    spec = importlib.util.spec_from_file_location('reference_bxml', args.reference)
    reference = importlib.util.module_from_spec(spec); spec.loader.exec_module(reference)
    class Buffer(ctypes.Structure):
        _fields_ = [('data', ctypes.c_void_p), ('size', ctypes.c_size_t)]
    lib = ctypes.CDLL(str(args.library.resolve()))
    lib.nxbxml_unpack.argtypes = [ctypes.c_void_p, ctypes.c_size_t, ctypes.c_int, ctypes.POINTER(Buffer), ctypes.POINTER(ctypes.c_void_p)]
    lib.nxbxml_pack.argtypes = [ctypes.c_void_p, ctypes.c_size_t, ctypes.POINTER(Buffer), ctypes.POINTER(ctypes.c_void_p)]
    lib.nxbxml_free.argtypes = [ctypes.c_void_p]
    def convert(data, pack=False):
        source = ctypes.create_string_buffer(data); result=Buffer(); error=ctypes.c_void_p()
        if pack: code = lib.nxbxml_pack(source,len(data),ctypes.byref(result),ctypes.byref(error))
        else: code = lib.nxbxml_unpack(source,len(data),0,ctypes.byref(result),ctypes.byref(error))
        try:
            if code: raise ValueError(ctypes.string_at(error).decode() if error.value else 'no error text')
            return ctypes.string_at(result.data,result.size)
        finally:
            lib.nxbxml_free(result.data); lib.nxbxml_free(error)
    buckets=collections.defaultdict(list)
    extensions={'.gim','.mtg','.scn','.scnex','.sfx','.animconfig','.animation','.xml','.nfx','.postprocess'}
    for path in args.resources.rglob('*'):
        if path.is_file() and path.suffix.lower() in extensions: buckets[path.suffix.lower()].append(path)
    rng=random.Random(872513)
    for paths in buckets.values():
        paths.sort(); rng.shuffle(paths)
    selected=[]
    # Round-robin extensions so small format families are represented.
    while len(selected)<args.samples and any(buckets.values()):
        for ext in sorted(buckets):
            if not buckets[ext] or len(selected)>=args.samples: continue
            path=buckets[ext].pop(); data=path.read_bytes()
            if data[:4]==bytes.fromhex('c159410d'): selected.append(path)
    report={'samples':len(selected),'passed':0,'binary_identical':0,'extensions':{},'failures':[],'source_set_sha256':''}
    digest=hashlib.sha256(); counts=collections.Counter()
    for path in selected:
        try:
            data=path.read_bytes(); original=reference.parse(data)
            xml=convert(data); ET.fromstring(xml)
            rebuilt=convert(xml,pack=True); decoded=reference.parse(rebuilt)
            assert comparable(original['nodes'])==comparable(decoded['nodes']), 'reference tree mismatch'
            assert wire_values(data)==wire_values(rebuilt), 'wire type/payload mismatch'
            assert convert(rebuilt)==xml, 'XML output unstable'
            report['passed']+=1; report['binary_identical']+=data==rebuilt; counts[path.suffix]+=1
            digest.update(str(path.relative_to(args.resources)).encode());digest.update(hashlib.sha256(data).digest())
        except Exception as error: report['failures'].append({'path':str(path.relative_to(args.resources)),'error':str(error)})
    report['extensions']=dict(sorted(counts.items()));report['source_set_sha256']=digest.hexdigest()
    text=json.dumps(report,indent=2)
    if args.report:
        with args.report.open('x',encoding='utf-8') as f:f.write(text+'\n')
    print(text)
    return bool(report['failures']) or not selected
if __name__=='__main__': raise SystemExit(main())
