#!/usr/bin/python3
"""AuroraOS Python application example."""
import os
import sys
print("Hello from Python on AuroraOS!")
print("Kernel:", os.uname().release)
print("Arguments:", sys.argv[1:])
