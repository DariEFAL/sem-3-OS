# Лабораторная работа №6–8 по ОС (3 семестр)

**Вариант 34:**

```
mkdir -p build && cd build
cmake ..
make
./scheduler ../config_ok.yaml
cd ..
```
========================================
SVACE CI
========================================
Project: svace_test/student-daefimova
Branch:  main
Commit:  1ff9db06
Type:    cmake
========================================
=== ENVIRONMENT ===
Svace version 6.0.260921
Initialized empty Svace project directory '/home/gitlab-runner/builds/vjDYxhVt5/0/svace_test/student-daefimova/.svace-dir'.
File permissions will be set with umask 'u=rwx,g=rwx,o=rx'.
========================================
BUILD
========================================
Project type: CMake
cmake version 3.28.3
g++ (Ubuntu 13.3.0-6ubuntu2~24.04.2) 13.3.0
✓ CMake build successful
========================================
SVACE ANALYSIS
========================================
✓ Svace analysis completed
========================================
FOUND DEFECTS
========================================
[TAINTED]
  TAINTED_PTR.PATH_TRAVERSAL: 1
[OTHER]
  LOCAL_VAR.HUGE: 1
Total warnings: 2
========================================
SVACE SUMMARY
========================================
Total warnings: 2
Results ID:     1fb94a6aa5ab137c0f88201e17c2f890c707cbf5
Project:        svace_test/student-daefimova
Branch:         main
Commit:         1ff9db06
Type:           cmake
========================================
UPLOAD TO SVACER
========================================
✓ Upload to Svacer successful
Svacer project:  svace-test-student-daefimova
Svacer branch:   main
Svacer snapshot: 1ff9db06
========================================
JOB SUCCESS
========================================