# 只使用 CPU 的後製和檢查程式。可與 Larch 的 GPU 算圖同時執行。
include Makefile
build/print: tools/print.cpp tools/focus.cpp tools/focus.hpp tools/glints.inc $(filter-out build/main.o,$(OBJECTS))
	TMPDIR="$(CURDIR)/build" $(CXX) $(filter-out -MMD -MP,$(CXXFLAGS)) $(filter-out %.hpp %.inc,$^) -o $@
build/compression: checks/codec.cpp | build
	TMPDIR="$(CURDIR)/build" $(CXX) $(filter-out -MMD -MP,$(CXXFLAGS)) $< -o $@
build/transients: checks/transients.cpp | build
	TMPDIR="$(CURDIR)/build" $(CXX) $(filter-out -MMD -MP,$(CXXFLAGS)) $< -o $@
build/repair: tools/repair.cpp tools/focus.cpp tools/focus.hpp $(filter-out build/main.o,$(OBJECTS))
	TMPDIR="$(CURDIR)/build" $(CXX) $(filter-out -MMD -MP,$(CXXFLAGS)) $(filter-out %.hpp,$^) -o $@
