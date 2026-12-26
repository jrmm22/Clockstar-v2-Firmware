#!/bin/bash

cd local/esp/esp-idf/
. ./export.sh
cd ../Clockstar-v2-Firmware

idf.py build
