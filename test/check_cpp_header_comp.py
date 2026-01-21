#! /usr/bin/python3

import os
import sys

start = './include'
start_pattern = ['#ifdef __cplusplus', 'extern "C" {', '#endif']
end_pattern = ['#ifdef __cplusplus', '}', '#endif']
code = 0

for root, _, files in os.walk(start):
    for file in files:
        if file == 'AtLib.h':
            continue
        fpath = os.path.join(root, file)
        with open(fpath, 'r') as f:
            si = 0
            ei = 0
            for line in f:
                if si != 3:
                    if start_pattern[si] == line.strip():
                        si = si + 1
                    else:
                        si = 0
                elif ei != 3:
                    if end_pattern[ei] == line.strip():
                        ei = ei + 1
                    else:
                        ei = 0
                else:
                    break

            if si != 3 or ei != 3:
                print(f'{fpath} is \033[31;1;4mnot\033[0m C++ protected!')
                code = 1
sys.exit(code)
