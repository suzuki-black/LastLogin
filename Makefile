# SPDX-License-Identifier: MIT
# LAST LOGIN — ASCII8 メガROM のビルド定義
#
#   make              bin/LastLogin.rom と bin/save.dsk
#   make GAME_LANG=en 英語版 bin/LastLogin_en.rom（訳は data/en/。訳の無い文字列は日本語のまま。tools/i18n.py）
#   make test         core/ の PC 単体テスト (gcc)
#   make lint         シナリオのフェアさの検査（仕様 §7.4）
#   make walk         全分岐の乱択探索（仕様 §11）。WALK=回数（既定 3000）。build/walk_report.txt
#   make run          openMSX (FS-A1ST, FDD あり) で起動（作者が遊ぶ用。本体の設定のまま）
#   make check        ヘッドレスで起動 → 診断・保存 → 第 1〜3 夜を自動で最後まで → 続きから → 第 4 夜に情報源を全部開く
#   make check-nav    ナビゲーションモードに従って、真犯人逮捕＋シオンが助かる結末に着くことを確認
#   make check-lurk   第 1 夜に一言も話さずに抜けると「ROM のまま」の結末になることを確認
#   make check-nodisk ディスク無しでも起動することを確認
#   make check-msx2   MSX2 機種で「turboR 専用」表示を確認
#   make release      VERSION の版で、日本語版と英語版の ROM・空のセーブディスク・LICENSE.txt を build/release/LastLogin-<版>.zip に
#   make clean
.DELETE_ON_ERROR:

CC       := sdcc
AS       := sdasz80
PYTHON   := python3
OPENMSX  := openmsx
# ★自動の検査は作者の settings.xml のコピーで起動する。openMSX は終了時に設定を書き戻すので、
#   そのまま起動すると作者の環境（音量・samples など）を上書きしてしまう。手で遊ぶ make run だけは本体の設定を使う
OMSX_SETTINGS = $(abspath $(B))/openmsx_settings.xml
OMSX_COPY = cp $(HOME)/.openMSX/share/settings.xml $(OMSX_SETTINGS) 2>/dev/null || printf "<!DOCTYPE settings SYSTEM 'settings.dtd'>\n<settings>\n  <settings/>\n</settings>\n" > $(OMSX_SETTINGS)
# 自動の検査は音を出さない（コピーの設定で mute。音の検査はメモリの値で見ているので、鳴らなくても変わらない）
OPENMSX_T = $(OPENMSX) -setting $(OMSX_SETTINGS) -command "set mute on"
MACHINE  ?= Panasonic_FS-A1ST
MACHINE_MSX2 ?= C-BIOS_MSX2_JP

B        := build
OBJ      := $(B)/obj
# 言語（シェルのロケールの LANG とぶつからない名前にした）。言語で変わるのは文字列とシナリオのデータだけで、
# C のコードと生成ヘッダは同じ。切り替えたら build/lang.txt が変わり、文字列とシナリオだけを作り直す
GAME_LANG ?= ja
export GAME_LANG
ROM      := bin/LastLogin$(if $(filter en,$(GAME_LANG)),_en).rom
LANG_TXT := $(B)/lang.txt
# ★切り替えたら印（stamp）を消して必ず作り直す。make 3.81 は時刻を秒で比べるので、続けて make すると
#   lang.txt の更新が同じ秒に埋もれ、前の言語のデータのまま ROM を作ってしまった
$(shell mkdir -p $(B); [ "`cat $(LANG_TXT) 2>/dev/null`" = "$(GAME_LANG)" ] || { echo $(GAME_LANG) > $(LANG_TXT); rm -f $(B)/text.stamp $(B)/scn.stamp; })
DSK      := bin/save.dsk
IHX      := $(B)/kernel.ihx
MAP      := $(IHX:.ihx=.map)
BANKSMK  := $(B)/banks.mk

# ページの割り当て（docs/MEMORY_MAP.md と揃える。ツールがはみ出しを止める）
TEXT_PAGES := 40
PCM_PAGES  := 40
BGM_PAGES  := 3
SCN_PAGES  := 6

# ソース→コードバンクの対応は docs/MEMORY_MAP.md が唯一の定義。そこから banks.mk を作って読む
-include $(BANKSMK)

# --disable-warning 158: 「定数 + 定数」が 127 を超えて u8 の引数に渡ると、値は正しいのに桁あふれ警告が出る
# --disable-warning 110: 「最適化で条件の流れを変えた」の通知
CFLAGS   := -mz80 --std-c99 --sdcccall 1 --opt-code-size --disable-warning 158 --disable-warning 110 -Isrc
LDFLAGS  := -mz80 --no-std-crt0 --code-loc 0x4010 --data-loc 0xC000 \
            $(foreach n,$(CODE_BANKS),-Wl-b_BANK$(n)=0x$(shell printf %X $(n))6010) -Wl-b_HOT=$(HOT_ADDR)

CSRC     := $(wildcard src/*.c src/sys/*.c src/core/*.c src/ui/*.c)
ASRC     := $(filter-out src/sys/crt0.s,$(wildcard src/sys/*.s))
GENH     := src/data/rompages.h src/data/screens.h src/data/text_ids.h src/data/bgm_data.h src/data/pcm_data.h src/data/scn_ids.h src/data/art_ids.h src/data/route.h src/data/title_pic.h src/data/night_pic.h
HDRS     := $(wildcard src/*.h src/*/*.h) $(GENH)
COBJ     := $(patsubst src/%.c,$(OBJ)/%.rel,$(CSRC))
AOBJ     := $(patsubst src/%.s,$(OBJ)/%.rel,$(ASRC)) $(OBJ)/far_stubs.rel
CRT0     := $(OBJ)/sys/crt0.rel

.PHONY: all test lint walk route run check check-nav check-lurk check-nodisk check-msx2 release clean

all: $(ROM) $(DSK)

# 1 回の実行で複数のファイルを作るものは、代表 1 つを本当の目標にして残りはそれに従わせる
# （macOS の make 3.81 は &: を知らない）
$(B)/text.stamp: tools/build_data.py tools/i18n.py data/text/ui.txt $(wildcard data/en/*) $(LANG_TXT)
	@mkdir -p $(B)
	$(PYTHON) tools/build_data.py src/data/text_ids.h $(TEXT_PAGES)
	@touch $@
src/data/text_ids.h: $(B)/text.stamp
	@:

# シナリオは画面の文言の後ろの文字列のページを使い、曲と PCM の名前を引くので、それらの後に作る
$(B)/scn.stamp: tools/build_scn.py tools/build_doc.py tools/build_art.py tools/build_req.py tools/build_end.py tools/scn_expr.py tools/build_data.py \
                tools/i18n.py data/npc.csv $(wildcard data/*.csv data/*.txt data/scn/*.scn data/doc/*.doc data/art/*.py data/en/*) \
                $(B)/text.stamp $(B)/bgm.stamp $(B)/pcm.stamp
	$(PYTHON) tools/build_scn.py src/data/scn_ids.h $(SCN_PAGES) $(TEXT_PAGES)
	@touch $@
src/data/scn_ids.h src/data/art_ids.h: $(B)/scn.stamp
	@:

src/data/route.h: tools/build_route.py data/nav/route.csv
	$(PYTHON) tools/build_route.py $@

$(B)/bgm.stamp: tools/mml.py $(wildcard data/bgm/*.mml)
	@mkdir -p $(B)
	$(PYTHON) tools/mml.py src/data/bgm_data.h $(BGM_PAGES) data/bgm/*.mml
	@touch $@
src/data/bgm_data.h: $(B)/bgm.stamp
	@:

$(B)/pcm.stamp: tools/gen_pcm.py $(wildcard data/pcm/*.py data/pcm/src/*.wav)
	@mkdir -p $(B)
	$(PYTHON) tools/gen_pcm.py src/data/pcm_data.h data/pcm $(PCM_PAGES)
	@touch $@
src/data/pcm_data.h: $(B)/pcm.stamp
	@:

# タイトルと夜の扉の絵（SCREEN 11。DECISIONS #76・#77）。元の絵（AI で作った絵）は生成の記録が入っているので
# git に入れず、作者の手元にだけ置く（.gitignore）。元の絵がある機械では変換し直して data/<名前>/ を更新する。
# 無い機械では git の data/<名前>/ からビルドする
TITLE_SRC := data/art/src/title_sc12_v1.png
NIGHT_SRC := data/art/src/night_v1.png
ifneq ($(wildcard $(TITLE_SRC)),)
data/title/pic.bin data/title/leds.txt &: tools/build_title.py $(TITLE_SRC)
	$(PYTHON) tools/build_title.py convert $(TITLE_SRC) data/title --leds
endif
ifneq ($(wildcard $(NIGHT_SRC)),)
data/night/pic.bin: tools/build_title.py $(NIGHT_SRC)
	@mkdir -p data/night
	$(PYTHON) tools/build_title.py convert $(NIGHT_SRC) data/night
endif
$(B)/title.stamp: tools/build_title.py data/title/pic.bin data/title/leds.txt
	@mkdir -p $(B)
	$(PYTHON) tools/build_title.py header data/title src/data/title_pic.h $(B)/title 4 TITLE
	@touch $@
src/data/title_pic.h: $(B)/title.stamp
	@:
$(B)/night.stamp: tools/build_title.py data/night/pic.bin
	@mkdir -p $(B)
	$(PYTHON) tools/build_title.py header data/night src/data/night_pic.h $(B)/night 4 NIGHT
	@touch $@
src/data/night_pic.h: $(B)/night.stamp
	@:

$(BANKSMK): docs/MEMORY_MAP.md tools/link_rom.py
	$(PYTHON) tools/link_rom.py header src/data/rompages.h $(BANKSMK)
src/data/rompages.h: $(BANKSMK)
	@:

$(B)/far_stubs.s: $(BANKSMK) tools/gen_far.py $(CSRC)
	$(PYTHON) tools/gen_far.py $(BANKSMK) $(B)/far_stubs.s src/data/screens.h
src/data/screens.h: $(B)/far_stubs.s
	@:

$(OBJ)/%.rel: src/%.c $(HDRS) Makefile $(BANKSMK)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(if $(HOT_OF_$<),--codeseg HOT --constseg HOT,$(if $(BANK_OF_$<),--codeseg BANK$(BANK_OF_$<) --constseg BANK$(BANK_OF_$<))) -c -o $@ $<

$(OBJ)/%.rel: src/%.s
	@mkdir -p $(dir $@)
	$(AS) -g -o $@ $<

$(OBJ)/far_stubs.rel: $(B)/far_stubs.s
	@mkdir -p $(dir $@)
	$(AS) -g -o $@ $<

# crt0 を必ず先頭に置く（_HEADER が 0x4000、領域の並びも crt0 が決める）
$(IHX): $(CRT0) $(AOBJ) $(COBJ)
	$(CC) $(LDFLAGS) -o $@ $(CRT0) $(AOBJ) $(COBJ)

$(ROM): $(IHX) $(B)/text.stamp $(B)/scn.stamp $(B)/bgm.stamp $(B)/pcm.stamp $(B)/title.stamp $(B)/night.stamp docs/MEMORY_MAP.md tools/link_rom.py tools/ram_used.py tools/check_banks.py
	$(PYTHON) tools/check_banks.py $(MAP) $(BANKSMK) $(OBJ)
	$(PYTHON) tools/link_rom.py rom $(IHX) $@
	@$(PYTHON) tools/ram_used.py $(MAP)

$(DSK): tools/mkblank_dsk.py
	@if [ ! -f $@ ]; then $(PYTHON) tools/mkblank_dsk.py $@; fi

# ---- PC 単体テスト ----
TESTS := $(wildcard tests/test_*.c)
CORE_PC := src/core/save.c src/core/fat12.c src/core/rng.c src/core/scn_vm.c src/core/scn_cond.c src/core/doc.c src/core/replay.c src/core/request.c src/core/ending.c tests/pc_stubs.c
test: $(B)/scn.stamp
	@mkdir -p $(B)/tests
	@set -e; for t in $(TESTS); do \
	  n=$$(basename $$t .c); \
	  gcc -std=c99 -Wall -Wextra -Werror -Isrc -o $(B)/tests/$$n $$t $(CORE_PC); \
	  $(B)/tests/$$n; \
	done

lint: $(B)/scn.stamp
	$(PYTHON) tools/lint_scn.py

WALK ?= 3000
walk: $(B)/scn.stamp
	@mkdir -p $(B)/tests
	gcc -std=c99 -O2 -Wall -Wextra -Werror -Isrc -o $(B)/tests/walk tests/walk.c $(CORE_PC)
	$(B)/tests/walk $(WALK)
	gcc -std=c99 -O2 -Wall -Wextra -Werror -Isrc -o $(B)/tests/route tests/route.c $(CORE_PC)
	$(B)/tests/route --check

# ナビゲーションモードの道筋を探す（真犯人逮捕＋シオンが助かる、行動の少ない道。tests/route.c）
route: $(B)/scn.stamp
	@mkdir -p $(B)/tests
	gcc -std=c99 -O2 -Wall -Wextra -Werror -Isrc -o $(B)/tests/route tests/route.c $(CORE_PC)
	$(B)/tests/route $(ROUTE)

# ---- openMSX ----
run: all
	$(OPENMSX) -machine $(MACHINE) -carta $(ROM) -romtype ASCII8 -diska $(DSK)

# 後始末はこの build のパスで絞る（pkill -f openmsx は他プロジェクトを巻き込む）
KILL_RUN = for p in `ps -eo pid,args | grep "[o]penmsx" | grep -F "$(abspath $(B))/$(1)" | awk '{print $$1}'`; do kill -9 $$p 2>/dev/null || true; done

# 自動試験（Tcl）が使う SaveData の欄の位置
$(B)/save_offsets.tcl: tests/save_offsets.c src/core/save.h src/config.h src/types.h
	@mkdir -p $(B)
	gcc -std=c99 -fpack-struct=1 -Isrc -o $(B)/save_offsets tests/save_offsets.c
	$(B)/save_offsets > $@

check: all $(B)/save_offsets.tcl
	@rm -rf $(B)/run && mkdir -p $(B)/run
	@cp $(ROM) $(B)/run/LastLogin.rom
	@$(PYTHON) tools/mkblank_dsk.py $(B)/run/save.dsk >/dev/null
	@$(OMSX_COPY)
	-OUT=$(abspath $(B))/run/check.txt SHOTDIR=$(abspath $(B))/run MAP=$(abspath $(MAP)) timeout 2400 \
	  $(OPENMSX_T) -machine $(MACHINE) -carta $(abspath $(B))/run/LastLogin.rom -romtype ASCII8 \
	  -diska $(abspath $(B))/run/save.dsk -script $(abspath openmsx/check.tcl) >/dev/null 2>&1
	@$(call KILL_RUN,run)
	@cat $(B)/run/check.txt
	@tail -1 $(B)/run/check.txt | grep -q "RESULT PASS"

# ナビゲーションモードの検査: 桃色のポインタだけを見て最後まで遊び、真犯人逮捕＋シオンが助かる結末に着くか（20 分ほど）
check-nav: all $(B)/save_offsets.tcl
	@rm -rf $(B)/runnav && mkdir -p $(B)/runnav
	@cp $(ROM) $(B)/runnav/LastLogin.rom
	@$(PYTHON) tools/mkblank_dsk.py $(B)/runnav/save.dsk >/dev/null
	@$(OMSX_COPY)
	-OUT=$(abspath $(B))/runnav/check.txt SHOTDIR=$(abspath $(B))/runnav MAP=$(abspath $(MAP)) timeout 3600 \
	  $(OPENMSX_T) -machine $(MACHINE) -carta $(abspath $(B))/runnav/LastLogin.rom -romtype ASCII8 \
	  -diska $(abspath $(B))/runnav/save.dsk -script $(abspath openmsx/nav.tcl) >/dev/null 2>&1
	@$(call KILL_RUN,runnav)
	@grep -v "^ " $(B)/runnav/check.txt
	@tail -1 $(B)/runnav/check.txt | grep -q "RESULT PASS"

# 第 1 夜に一言も話さずに抜けると、その夜で「ROM のまま」の結末になる（DECISIONS #67）
check-lurk: all $(B)/save_offsets.tcl
	@rm -rf $(B)/runlurk && mkdir -p $(B)/runlurk
	@cp $(ROM) $(B)/runlurk/LastLogin.rom
	@$(PYTHON) tools/mkblank_dsk.py $(B)/runlurk/save.dsk >/dev/null
	@$(OMSX_COPY)
	-NAV_SILENT=1 OUT=$(abspath $(B))/runlurk/check.txt SHOTDIR=$(abspath $(B))/runlurk MAP=$(abspath $(MAP)) timeout 900 \
	  $(OPENMSX_T) -machine $(MACHINE) -carta $(abspath $(B))/runlurk/LastLogin.rom -romtype ASCII8 \
	  -diska $(abspath $(B))/runlurk/save.dsk -script $(abspath openmsx/nav.tcl) >/dev/null 2>&1
	@$(call KILL_RUN,runlurk)
	@grep -v "^ " $(B)/runlurk/check.txt
	@tail -1 $(B)/runlurk/check.txt | grep -q "RESULT PASS"

check-nodisk: all $(B)/save_offsets.tcl
	@rm -rf $(B)/run3 && mkdir -p $(B)/run3
	@cp $(ROM) $(B)/run3/LastLogin.rom
	@$(OMSX_COPY)
	-NODISK=1 OUT=$(abspath $(B))/run3/check.txt SHOTDIR=$(abspath $(B))/run3 MAP=$(abspath $(MAP)) timeout 90 \
	  $(OPENMSX_T) -machine $(MACHINE) -carta $(abspath $(B))/run3/LastLogin.rom -romtype ASCII8 \
	  -script $(abspath openmsx/check.tcl) >/dev/null 2>&1
	@$(call KILL_RUN,run3)
	@cat $(B)/run3/check.txt
	@tail -1 $(B)/run3/check.txt | grep -q "RESULT PASS"

check-msx2: all
	@rm -rf $(B)/run2 && mkdir -p $(B)/run2
	@cp $(ROM) $(B)/run2/LastLogin.rom
	@$(OMSX_COPY)
	-OUT=$(abspath $(B))/run2/check.txt SHOTDIR=$(abspath $(B))/run2 timeout 60 \
	  $(OPENMSX_T) -machine $(MACHINE_MSX2) -carta $(abspath $(B))/run2/LastLogin.rom -romtype ASCII8 \
	  -script $(abspath openmsx/check_msx2.tcl) >/dev/null 2>&1
	@$(call KILL_RUN,run2)
	@cat $(B)/run2/check.txt
	@grep -q "turboR only" $(B)/run2/check.txt

# ★版は VERSION が唯一の定義。タイトルの版の表示（日本語版・英語版の TITLE_VER）が揃っていなければ止める
VERSION := $(shell cat VERSION)
REL     := $(B)/release/LastLogin-$(VERSION)
release:
	@grep -q "^TITLE_VER	ver $(VERSION)$$" data/text/ui.txt || { echo "data/text/ui.txt の TITLE_VER が VERSION（$(VERSION)）と違う"; exit 1; }
	@grep -q "^TITLE_VER	ver $(VERSION) EN$$" data/en/ui.txt || { echo "data/en/ui.txt の TITLE_VER が VERSION（$(VERSION)）と違う"; exit 1; }
	$(MAKE) GAME_LANG=en
	$(MAKE) GAME_LANG=ja
	rm -rf $(REL) $(REL).zip && mkdir -p $(REL)
	cp bin/LastLogin.rom "$(REL)/LastLogin [ASCII8].rom"
	cp bin/LastLogin_en.rom "$(REL)/LastLogin (English) [ASCII8].rom"
	cp $(DSK) "$(REL)/LastLogin save.dsk"
	cp LICENSE $(REL)/LICENSE.txt
	cd $(B)/release && zip -qrX LastLogin-$(VERSION).zip LastLogin-$(VERSION)
	@cd $(REL) && shasum -a 256 *.rom

clean:
	rm -rf $(B) bin/LastLogin.rom bin/LastLogin_en.rom src/data/*.h
