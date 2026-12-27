-- license:BSD-3-Clause
---------------------------------------------------------------------------
--
--   myosd.lua
--
--   Rules for building libMAME4droid.so: --osd=myosd, Android only.
--   Unlike the stock OSDs it does not go through modules.lua, because only
--   the modules osd_common_t::register_options() lists under OSD_DROID are
--   compiled in.
--
---------------------------------------------------------------------------

BASE_TARGETOS = "unix"

-- libraries that only the stock OSDs' modules need
for _, name in ipairs { "NO_USE_MIDI", "NO_USE_PORTAUDIO" } do
	newoption {
		trigger = name,
		description = "Not used by this OSD",
		allowed = { { "1", "Disabled" } },
	}
	_OPTIONS[name] = "1"
end

local MYOSD = MAME_DIR .. "src/osd/myosd/"
local MODULES = MAME_DIR .. "src/osd/modules/"

function maintargetosdoptions(_target, _subtarget)
	targetprefix "lib"
	targetname "MAME4droid"
	targetextension ".so"
	linkoptions {
		"-shared",
		"-static-libstdc++",
		"-Wl,-soname,libMAME4droid.so",
		"-Wl,-z,max-page-size=16384", -- 16 KB page devices
		"-Wl,--gc-sections",
	}
	links {
		"EGL",
		"GLESv1_CM",
		"GLESv3",
		"OpenSLES",
	}
end

local function myosd_includes()
	includedirs {
		MYOSD,
		MYOSD .. "droid",
		MYOSD .. "file",
		MYOSD .. "netplay",
		MYOSD .. "renderer",
		MAME_DIR .. "src/emu",
		MAME_DIR .. "src/devices",
		MAME_DIR .. "src/frontend/mame",
		MAME_DIR .. "src/osd",
		MAME_DIR .. "src/osd/modules/file",
		MAME_DIR .. "src/osd/modules/render",
		MAME_DIR .. "src/lib",
		MAME_DIR .. "src/lib/util",
		MAME_DIR .. "3rdparty",
	}
end

project ("qtdbg_" .. _OPTIONS["osd"])
	uuid (os.uuid("qtdbg_" .. _OPTIONS["osd"]))
	kind (LIBTYPE)

	dofile("myosd_cfg.lua")
	myosd_includes()
	files {
		MODULES .. "debugger/none.cpp",
	}

project ("osd_" .. _OPTIONS["osd"])
	uuid (os.uuid("osd_" .. _OPTIONS["osd"]))
	kind (LIBTYPE)

	removeflags {
		"SingleOutputDir",
	}

	dofile("myosd_cfg.lua")
	myosd_includes()

	files {
		MYOSD .. "*.cpp",
		MYOSD .. "*.h",
		MYOSD .. "droid/droid_font.cpp",
		MYOSD .. "droid/myosd_droid.cpp",
		MYOSD .. "droid/opensl_snd.cpp",
		MYOSD .. "modules/*.cpp",
		MYOSD .. "netplay/*.cpp",
		MYOSD .. "renderer/*.cpp",

		MAME_DIR .. "src/osd/osdepend.h",
		MAME_DIR .. "src/osd/watchdog.cpp",
		MAME_DIR .. "src/osd/interface/*.cpp",
		MODULES .. "osdwindow.cpp",
		MODULES .. "diagnostics/none.cpp",
		MODULES .. "font/font_none.cpp",
		MODULES .. "input/assignmenthelper.cpp",
		MODULES .. "input/input_common.cpp",
		MODULES .. "input/input_none.cpp",
		MODULES .. "lib/osdobj_common.cpp",
		MODULES .. "midi/none.cpp",
		MODULES .. "monitor/monitor_common.cpp",
		MODULES .. "netdev/netdev_common.cpp",
		MODULES .. "netdev/none.cpp",
		MODULES .. "output/none.cpp",
		MODULES .. "render/drawnone.cpp",
		MODULES .. "sound/none.cpp",
		MODULES .. "sound/sound_module.cpp",
	}

project ("ocore_" .. _OPTIONS["osd"])
	uuid (os.uuid("ocore_" .. _OPTIONS["osd"]))
	kind (LIBTYPE)

	removeflags {
		"SingleOutputDir",
	}

	dofile("myosd_cfg.lua")
	myosd_includes()

	files {
		MAME_DIR .. "src/osd/osdcore.cpp",
		MAME_DIR .. "src/osd/strconv.cpp",
		MAME_DIR .. "src/osd/osdsync.cpp",
		MODULES .. "osdmodule.cpp",
		MYOSD .. "droid/osdlib.cpp",
		MYOSD .. "file/*.cpp",
	}
