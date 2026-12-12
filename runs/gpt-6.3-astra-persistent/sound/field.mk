# 執行 make -f sound/field.mk field。使用既有的場景模組，音訊計算只用 CPU。
include Makefile
.PHONY: field
build/field: sound/field.cpp sound/pavement.hpp $(filter-out build/main.o,$(OBJECTS))
	TMPDIR="$(CURDIR)/build" $(CXX) $(CXXFLAGS) $(filter-out %.hpp,$^) -fopenmp -o $@
field: build/field
	build/field out/temp/audio
