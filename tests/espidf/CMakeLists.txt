cmake_minimum_required(VERSION 3.16.0)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
# A fixed version keeps ESP-IDF from running git describe on this repository.
set(PROJECT_VER "2.0.0")
project(version_espidf)
