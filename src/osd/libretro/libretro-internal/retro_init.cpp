#ifdef __GNUC__
#include <unistd.h>
#endif
#include <stdint.h>
#include <string.h>
#include <fstream>
#include <string>

#include "osdepend.h"
#include "emu.h"
#include "render.h"
#include "ui/uimain.h"
#include "uiinput.h"
#include "drivenum.h"
#include "corestr.h"
#include "path.h"

#include "libretro.h"
#include "options.h"
#include "osdepend.h"

#include "modules/lib/osdobj_common.h"
#include "modules/lib/osdlib.h"
#include "modules/osdmodule.h"
#include "modules/font/font_module.h"

#include "libretro_shared.h"
#include "libretro_vfs.h"

#include "emuopts.h"
#include "romload.h"
#include "../frontend/mame/mame.h"

#include <stdio.h>
#include <sys/stat.h>

#define UINT16 uint16_t
#define INT16 int16_t
#define UINT32 uint32_t
#define INT32 int32_t
#define UINT8 uint8_t
#define INT8 int8_t

#define ARGC_SIZE 128

#ifdef _WIN32
const char slash      = '\\';
const char *slash_str = "\\";
#else
const char slash      = '/';
const char *slash_str = "/";
#endif

// state
int mame_reset = -1;

// core options
int  lightgun_mode = RETRO_SETTING_LIGHTGUN_MODE_DISABLED;
int  lightgun_offscreen_mode = RETRO_SETTING_LIGHTGUN_OFFSCREEN_MODE_FREE;
bool mouse_enable = false;
bool cheats_enable = false;
bool boot_to_osd_enable = false;
bool boot_to_bios_enable = false;
bool softlist_enable = false;
bool softlist_auto = false;
bool autoloadfastforward = false;
bool write_config_enable = false;
bool read_config_enable = false;
bool auto_save_enable = false;
bool throttle_enable = false;
bool game_specific_saves_enable = false;
bool buttons_profiles = true;
bool mame_paths_enable = false;
bool mame_4way_enable = false;
char mame_4way_map[256];
char joystick_deadzone[8];
char joystick_saturation[8];
char joystick_threshold[8];
char alternate_renderer = 0;

// emu flags
static bool arcade = false;
static int FirstTimeUpdate = 1;
int rotation_mode = ROTATION_MODE_LIBRETRO;
int libretro_rotation_allow = 0;
int internal_rotation_allow = 0;
int thread_mode = 0;

// rom file name and path
char g_rom_dir[RETRO_PATH_MAX];
static char cmd_rom_dir[RETRO_PATH_MAX];
char mediaType[10];
static char MgamePath[RETRO_PATH_MAX];
static char MparentPath[RETRO_PATH_MAX];
static char MgameName[RETRO_PATH_MAX];
static char MsystemName[RETRO_PATH_MAX];
static char gameName[RETRO_PATH_MAX];

bool get_MgamePath(void)
{
   return (MgamePath[0]) ? true : false;
}

// args for commandline
static char ARGUV[ARGC_SIZE][RETRO_PATH_MAX];
static unsigned char ARGUC = 0;

// args for cores
static char XARGV[ARGC_SIZE][RETRO_PATH_MAX];
static unsigned char XARGC = 0;
static const char* xargv_cmd[ARGC_SIZE];

static char CMDFILE[4096];

// path configuration
#define NB_OPTPATH 14

static const char *dir_name[NB_OPTPATH] =
{
   "cfg",
   "diff",
   "nvram",
   "input",
   "states",
   "snaps",

   "artwork",
   "cheat",
   "hash",
   "ini",
   "plugins",
   "samples",
   "crosshair",
   ""
};

static const char *opt_name[NB_OPTPATH] =
{
    "-cfg_directory",
    "-diff_directory",
    "-nvram_directory",
    "-input_directory",
    "-state_directory",
    "-snapshot_directory",

    "-artpath",
    "-cheatpath",
    "-hashpath",
    "-inipath",
    "-pluginspath",
    "-samplepath",
    "-crosshairpath",
    "-homepath"
};

int opt_type[NB_OPTPATH] =
{
   // 0 for save_dir | 1 for system_dir
   0,0,0,0,0,0,
   1,1,1,1,1,1,1,1
};

//============================================================
//  main
//============================================================
static int parsePath(const char *path, char *gamePath, char *gameName)
{
   int i;
   int slashIndex = -1;
   int dotIndex   = -1;
   int quoteIndex = -1;
   int len        = strlen(path);

   if (len < 1)
      return 0;

   for (i = 0; i < len; i++)
   {
      if (path[i] == '\"')
      {
         quoteIndex = i;
         break;
      }
   }

   for (i = len - 1; i >= 0; i--)
   {
      if (path[i] == slash)
      {
         slashIndex = i;
         break;
      }
      else
      if (path[i] == '.')
         dotIndex = i;
   }
   if (slashIndex < 0 && dotIndex > 0)
   {
        strcpy(gamePath, ".\0");
        strncpy(gameName, path, dotIndex);
        gameName[dotIndex] = 0;
        return 1;
   }

   if (slashIndex < 0 || dotIndex < 0)
      return 0;

   if (quoteIndex > -1)
      strncpy(gamePath, path + (quoteIndex + 1), slashIndex - (quoteIndex + 1));
   else
      strncpy(gamePath, path, slashIndex);
   gamePath[slashIndex] = 0;

   strncpy(gameName, path + (slashIndex + 1), dotIndex - (slashIndex + 1));
   gameName[dotIndex - (slashIndex + 1)] = 0;

   return 1;
}

static int parseSystemName(const char *path, char *systemName)
{
   int i, j = 0;
   int slashIndex[2] = {-1, -1};
   int len = strlen(path);

   if (len < 1)
      return 0;

   for (i = len - 1; i >= 0; i--)
   {
      if (j < 2)
      {
         if (path[i] == slash)
         {
            slashIndex[j] = i;
            j++;
         }
      }
      else
         break;
   }

   if (slashIndex[0] < 0 || slashIndex[1] < 0)
      return 0;

   strncpy(systemName, path + (slashIndex[1] + 1), slashIndex[0] - slashIndex[1] - 1);
   return 1;
}

static int parseParentPath(const char *path, char *parentPath)
{
   int i, j = 0;
   int slashIndex[2] = {-1, -1};
   int quoteIndex    = -1;
   int len = strlen(path);

   if (len < 1)
      return 0;

   for (i = 0; i < len; i++)
   {
      if (path[i] == '\"')
      {
         quoteIndex = i;
         break;
      }
   }

   for (i = len - 1; i >= 0; i--)
   {
      if (j < 2)
      {
         if (path[i] == slash)
         {
            slashIndex[j] = i;
            j++;
         }
      }
      else
         break;
   }

   if (slashIndex[0] < 0 || slashIndex[1] < 0)
      return 0;

   if (quoteIndex > -1)
      strncpy(parentPath, path + (quoteIndex + 1), slashIndex[1] - (quoteIndex + 1));
   else
      strncpy(parentPath, path, slashIndex[1]);
   return 1;
}

static int getGameInfo(const char *gameName, int *rotation, int *driverIndex, bool *arcade)
{
   int gameFound = 0;
   int num       = driver_list::find(gameName);

   if (!gameName[0])
      return gameFound;

   log_cb(RETRO_LOG_DEBUG, "Searching for driver: %s\n", gameName);
   *driverIndex  = num;

   if (num != -1)
   {
      int flags = driver_list::driver(num).flags;
      gameFound = 1;

      if (flags & MACHINE_TYPE_ARCADE)
      {
         *arcade = true;
         log_cb(RETRO_LOG_DEBUG, "System type: ARCADE\n");
      }
      else if (flags & MACHINE_TYPE_CONSOLE)
      {
         log_cb(RETRO_LOG_DEBUG, "System type: CONSOLE\n");
      }
      else if (flags & MACHINE_TYPE_COMPUTER)
      {
         log_cb(RETRO_LOG_DEBUG, "System type: COMPUTER\n");
      }

      *rotation = flags & 0x7;
      if ((flags & ROT270) == ROT270)
      {
         flags -= ROT270;
         log_cb(RETRO_LOG_DEBUG, "Screen rotation: 270deg\n");
      }
      else if ((flags & ROT180) == ROT180)
      {
         flags -= ROT180;
         log_cb(RETRO_LOG_DEBUG, "Screen rotation: 180deg\n");
      }
      else if ((flags & ROT90) == ROT90)
      {
         flags -= ROT90;
         log_cb(RETRO_LOG_DEBUG, "Screen rotation: 90deg\n");
      }

      if ((flags & ORIENTATION_FLIP_X) == ORIENTATION_FLIP_X)
         log_cb(RETRO_LOG_DEBUG, "Screen orientation: flip x\n");
      else if ((flags & ORIENTATION_FLIP_Y) == ORIENTATION_FLIP_Y)
         log_cb(RETRO_LOG_DEBUG, "Screen orientation: flip y\n");
      else if ((flags & ORIENTATION_SWAP_XY) == ORIENTATION_SWAP_XY)
         log_cb(RETRO_LOG_DEBUG, "Screen orientation: swap xy\n");

      log_cb(RETRO_LOG_INFO, "Game name: %s\n", driver_list::driver(num).name);
      log_cb(RETRO_LOG_INFO, "Game description: %s\n", driver_list::driver(num).type.fullname());
   }

   return gameFound;
}

/* Name of the only machine driver compiled into this core, or nullptr when there are several. */
static const char *sole_system_name(void)
{
   const char *name = nullptr;

   for (int i = 0; i < driver_list::total(); i++)
   {
      const char *candidate = driver_list::driver(i).name;
      if (!strcmp(candidate, "___empty"))
         continue;
      if (name)
         return nullptr;
      name = candidate;
   }
   return name;
}

/* True when ext (no dot) appears, ignoring case, in a comma-separated extension list. */
static bool extension_listed(const char *list, const char *ext)
{
   size_t len = strlen(ext);

   while (list && *list)
   {
      const char *comma = strchr(list, ',');
      size_t item = comma ? (size_t)(comma - list) : strlen(list);
      if (item == len && !core_strnicmp(list, ext, len))
         return true;
      list = comma ? comma + 1 : nullptr;
   }
   return false;
}

/* Writes "-<brief instance name>" of the driver's first image device that accepts the file's
 * extension into out. Returns false when no image device takes the extension. */
static bool media_switch_for_file(const game_driver &driver, const char *path, char *out, size_t size)
{
   const char *dot = strrchr(path, '.');

   if (!dot || !dot[1])
      return false;

   emu_options options;
   machine_config config(driver, options);
   for (device_image_interface &image : image_interface_enumerator(config.root_device()))
   {
      if (extension_listed(image.file_extensions(), dot + 1))
      {
         snprintf(out, size, "-%s", image.brief_instance_name().c_str());
         return true;
      }
   }
   return false;
}

#ifdef __EMSCRIPTEN__
/* Moves ROM files of the driver and its devices that sit loose in dir into dir/<driver name>,
 * where MAME's ROM search looks for them. Nothing moves when dir already holds the set as a
 * folder or as a .zip or .7z archive. Emscripten builds only: web frontends such as EmulatorJS
 * unpack a BIOS archive beside the content in their own in-memory file system, while on other
 * platforms the files belong to the user. */
static void adopt_loose_roms(const game_driver &driver, const char *dir)
{
   char setdir[RETRO_PATH_MAX];
   char loose[RETRO_PATH_MAX];
   char placed[RETRO_PATH_MAX];
   const char *sep = (dir[0] && dir[strlen(dir) - 1] == '/') ? "" : "/";
   struct stat st;
   bool made = false;
   int moved = 0;

   snprintf(setdir, sizeof(setdir), "%s%s%s", dir, sep, driver.name);
   if (stat(setdir, &st) == 0)
      return;
   snprintf(loose, sizeof(loose), "%s.zip", setdir);
   if (stat(loose, &st) == 0)
      return;
   snprintf(loose, sizeof(loose), "%s.7z", setdir);
   if (stat(loose, &st) == 0)
      return;

   emu_options options;
   machine_config config(driver, options);
   for (device_t &device : device_enumerator(config.root_device()))
   {
      for (const rom_entry *region = rom_first_region(device); region; region = rom_next_region(region))
      {
         for (const rom_entry *rom = rom_first_file(region); rom; rom = rom_next_file(rom))
         {
            snprintf(loose, sizeof(loose), "%s%s%s", dir, sep, ROM_GETNAME(rom));
            if (stat(loose, &st) != 0)
               continue;
            if (!made)
            {
               if (mkdir(setdir, 0777) != 0)
               {
                  log_cb(RETRO_LOG_ERROR, "Cannot create %s for loose ROM files\n", setdir);
                  return;
               }
               made = true;
            }
            snprintf(placed, sizeof(placed), "%s/%s", setdir, ROM_GETNAME(rom));
            if (rename(loose, placed) == 0)
               moved++;
            else
               log_cb(RETRO_LOG_ERROR, "Cannot move %s to %s\n", loose, placed);
         }
      }
   }
   if (moved)
      log_cb(RETRO_LOG_INFO, "Moved %d loose ROM files into %s\n", moved, setdir);
}
#endif

/* Memory card devices whose card this core keeps in the frontend's save RAM, each with the
 * exact image size the device accepts. */
#define MEMCARD_SRAM_MAX 32768
static const struct
{
   const char *device;
   size_t size;
} sram_memcards[] = {
   { "ds6417", 32768 },
};

/* The inserted card as the frontend sees it, RETRO_MEMORY_SAVE_RAM, which the frontend keeps as
 * the content's save file. memcard_size is 0 while no card is inserted. */
uint8_t memcard_sram[MEMCARD_SRAM_MAX];
size_t memcard_size;

/* Card contents at the last sync, a buffer for reading the image back, and the image file that
 * MAME's memory card device reads and writes. */
static uint8_t memcard_shadow[MEMCARD_SRAM_MAX];
static uint8_t memcard_read[MEMCARD_SRAM_MAX];
static char memcard_path[RETRO_PATH_MAX];

/* Writes save RAM to the card image file. */
static bool memcard_write_file(void)
{
   FILE *file = fopen(memcard_path, "wb");
   bool ok = file && fwrite(memcard_sram, 1, memcard_size, file) == memcard_size;

   if (file && fclose(file) != 0)
      ok = false;
   if (!ok)
      log_cb(RETRO_LOG_ERROR, "Cannot write the memory card image %s\n", memcard_path);
   return ok;
}

/* Inserts a blank card in the driver's first supported memory card slot: zeroes save RAM,
 * writes the image file into the save directory and puts the slot's media switch into out.
 * Returns false, with no card inserted, when the driver has no supported slot or the image
 * cannot be written. */
static bool memcard_prepare(const game_driver &driver, char *out, size_t size)
{
   const char *dir = (retro_save_directory && retro_save_directory[0]) ? retro_save_directory : ".";
   const char last = dir[strlen(dir) - 1];
   const char *sep = (last == '/' || last == slash) ? "" : slash_str;
   emu_options options;
   machine_config config(driver, options);

   memcard_size = 0;
   for (device_image_interface &image : image_interface_enumerator(config.root_device()))
   {
      for (const auto &card : sram_memcards)
      {
         if (strcmp(image.device().shortname(), card.device))
            continue;
         snprintf(memcard_path, sizeof(memcard_path), "%s%s%s-memcard.bin", dir, sep, driver.name);
         memcard_size = card.size;
         memset(memcard_sram, 0, sizeof(memcard_sram));
         memcpy(memcard_shadow, memcard_sram, memcard_size);
         if (!memcard_write_file())
         {
            memcard_size = 0;
            return false;
         }
         snprintf(out, size, "-%s", image.instance_name().c_str());
         log_cb(RETRO_LOG_INFO, "Memory card %s inserted, kept in save RAM\n", memcard_path);
         return true;
      }
   }
   return false;
}

/* Frontend to card, before a frame: save RAM the frontend changed, as when it loads a save, is
 * written to the image, and the card is reinserted so MAME reads the new contents. */
void memcard_sync_in(void)
{
   if (!memcard_size || !memcmp(memcard_sram, memcard_shadow, memcard_size))
      return;
   if (!memcard_write_file())
      return;
   memcpy(memcard_shadow, memcard_sram, memcard_size);

   running_machine *machine = mame_machine_manager::instance() ? mame_machine_manager::instance()->machine() : nullptr;
   if (!machine)
      return;
   for (device_image_interface &image : image_interface_enumerator(machine->root_device()))
   {
      for (const auto &card : sram_memcards)
      {
         if (strcmp(image.device().shortname(), card.device))
            continue;
         image.unload();
         auto [err, message] = image.load(memcard_path);
         if (err)
            log_cb(RETRO_LOG_ERROR, "Reinserting the memory card %s failed: %s\n", memcard_path, message.c_str());
         return;
      }
   }
}

/* Card to frontend, after a frame: writes MAME made to the card image are copied into save RAM. */
void memcard_sync_out(void)
{
   if (!memcard_size)
      return;

   FILE *file = fopen(memcard_path, "rb");
   if (!file)
   {
      log_cb(RETRO_LOG_ERROR, "Cannot read the memory card image %s\n", memcard_path);
      return;
   }
   size_t got = fread(memcard_read, 1, memcard_size, file);
   fclose(file);
   if (got == memcard_size && memcmp(memcard_read, memcard_shadow, memcard_size))
   {
      memcpy(memcard_shadow, memcard_read, memcard_size);
      memcpy(memcard_sram, memcard_read, memcard_size);
   }
}

void Extract_AllPath(const char *srcpath)
{
   if (!srcpath[0])
      return;

   /* Split the path to directory
    * and the name without the zip extension. */
   int result = parsePath(srcpath, MgamePath, MgameName);

   if (result == 0)
   {
      strcpy(MgameName, srcpath);
      log_cb(RETRO_LOG_ERROR, "Error parsing game path: \"%s\"\n", srcpath);
   }

   /* Split the path to directory and
    * the name without the zip extension. */
   result = parseSystemName(srcpath, MsystemName);

   if (result == 0)
   {
      strcpy(MsystemName, srcpath);
      log_cb(RETRO_LOG_ERROR, "Error parsing system name: \"%s\"\n", srcpath);
   }

   /* Get the parent path. */
   result = parseParentPath(srcpath, MparentPath);

   if (result == 0)
   {
      strcpy(MparentPath, srcpath);
      log_cb(RETRO_LOG_ERROR, "Error parsing parent path: \"%s\"\n", srcpath);
   }

   log_cb(RETRO_LOG_DEBUG, "Path extraction result: File name = \"%s\"\n", srcpath);
   log_cb(RETRO_LOG_DEBUG, "Path extraction result: Game name = \"%s\"\n", MgameName);
   log_cb(RETRO_LOG_DEBUG, "Path extraction result: System name = \"%s\"\n", MsystemName);
   log_cb(RETRO_LOG_DEBUG, "Path extraction result: Game path = \"%s\"\n", MgamePath);
   log_cb(RETRO_LOG_DEBUG, "Path extraction result: Parent path = \"%s\"\n", MparentPath);
}

static void Add_Option(const char *option)
{
   if (XARGC >= ARGC_SIZE)
   {
      log_cb(RETRO_LOG_ERROR, "%s: XARGC overflow, dropping option: \"%s\".\n", __func__, option);
      return;
   }
   sprintf(XARGV[XARGC++], "%s", option);
}

static void Set_Rotation_Option(int gameRot)
{
   int screenRot = 0;
   bool norotate = false;

   /* Force internal rotation when booting to osd */
   if (boot_to_osd_enable)
      rotation_mode = 1;

   switch (gameRot)
   {
      case 7: /* All flags (shtrider) */
      case 4: /* Only ORIENTATION_SWAP_XY (ladyfrog, kick) */
         screenRot = 3;
         gameRot  -= ROT270;
         break;
      case ROT90: /* 5: ORIENTATION_SWAP_XY | ORIENTATION_FLIP_X */
         screenRot = 3;
         gameRot   = 0;
         break;
      case ROT180: /* 3: ORIENTATION_FLIP_X | ORIENTATION_FLIP_Y */
         screenRot = 2;
         gameRot   = 0;
         break;
      case ROT270: /* 6: ORIENTATION_SWAP_XY | ORIENTATION_FLIP_Y */
         screenRot = 1;
         gameRot   = 0;
         break;
      case ROT0:
      default:
         break;
   }

   libretro_rotation_allow = 0;
   internal_rotation_allow = 0;

   if (rotation_mode == ROTATION_MODE_LIBRETRO && environ_cb(RETRO_ENVIRONMENT_SET_ROTATION, &screenRot))
   {
      /* Allow libretro rotation */
      libretro_rotation_allow = 1;
      Add_Option((char*)"-norotate");
      norotate = true;
   }
   else if (rotation_mode == ROTATION_MODE_INTERNAL)
   {
      /* Allow internal rotation */
      internal_rotation_allow = 1;
   }
   else if (rotation_mode == ROTATION_MODE_TATE_ROL)
   {
      /* Allow internal rotation */
      internal_rotation_allow = 1;
      Add_Option((char*)"-rotate");
      Add_Option((char*)"-rol");
      Add_Option((char*)"-autorol");
   }
   else if (rotation_mode == ROTATION_MODE_TATE_ROR)
   {
      /* Allow internal rotation */
      internal_rotation_allow = 1;
      Add_Option((char*)"-rotate");
      Add_Option((char*)"-ror");
      Add_Option((char*)"-autoror");
   }
   else
   {
      Add_Option((char*)"-norotate");
      norotate = true;

      /* Hack for none rotation mode to allow aspect flip,
       * since libretro rotation disabled in frontend
       * does not behave the same as rotation disabled
       * for some reason.. */
      if (rotation_mode == 0)
         internal_rotation_allow = 1;
   }

   if (norotate)
   {
      if (gameRot & ORIENTATION_FLIP_X)
         Add_Option((char*)"-flipx");
      else if (gameRot & ORIENTATION_FLIP_Y)
         Add_Option((char*)"-flipy");
   }
}

static void Set_Default_Option(void)
{
   /* some hardcoded default options. */

   XARGC = 0;
   Add_Option(CORE_NAME);

   Add_Option("-joystick");
   Add_Option("-joystick_deadzone");
   Add_Option(joystick_deadzone);
   Add_Option("-joystick_saturation");
   Add_Option(joystick_saturation);
   Add_Option("-joystick_threshold");
   Add_Option(joystick_threshold);

   if (mame_4way_enable)
   {
      Add_Option("-joystick_map");
      Add_Option(mame_4way_map);
   }

   if (mouse_enable)
   {
      Add_Option("-mouse");
      Add_Option("-multimouse");
   }
   else
      Add_Option("-nomouse");

   if (lightgun_mode != RETRO_SETTING_LIGHTGUN_MODE_DISABLED)
      Add_Option("-lightgun");
   else
      Add_Option("-nolightgun");

   if (throttle_enable)
      Add_Option("-throttle");
   else
      Add_Option("-nothrottle");

   if (cheats_enable)
      Add_Option("-cheat");
   else
      Add_Option("-nocheat");

   if (write_config_enable)
      Add_Option("-writeconfig");

   if (read_config_enable)
      Add_Option("-readconfig");
   else
      Add_Option("-noreadconfig");

   if (auto_save_enable)
      Add_Option("-autosave");

   if (game_specific_saves_enable)
   {
      char option[1024];
      Add_Option("-statename");
      snprintf(option, sizeof(option), "%%g/%s", MgameName);
      Add_Option(option);
   }

   Add_Option("-update_in_pause");
}

static void Set_Path_Option(void)
{
   int i;
   char tmp_dir[4096];

   if (mame_paths_enable)
      return;

   /* Setup path option according to retro (save/system) directory,
    * or current if NULL. */
   for (i = 0; i < NB_OPTPATH; i++)
   {
      Add_Option((char*)(opt_name[i]));

      if (opt_type[i] == 0)
      {
         snprintf(tmp_dir, sizeof(tmp_dir), "%s%c%s%c%s",
               (retro_save_directory) ? retro_save_directory : ".",
               slash, CORE_NAME, slash, dir_name[i]);
      }
      else
      {
         snprintf(tmp_dir, sizeof(tmp_dir), "%s%c%s%c%s",
               (retro_system_directory) ? retro_system_directory : ".",
               slash, CORE_NAME, slash, dir_name[i]);
      }

      Add_Option((char*)(tmp_dir));
   }

   if (boot_to_osd_enable || !g_rom_dir[0])
      return;

   Add_Option((char*)"-rompath");

   if (retro_system_directory)
      snprintf(tmp_dir, sizeof(tmp_dir), "%s;%s%c%s%c%s;%s%c%s%c%s",
            g_rom_dir,
            retro_system_directory, slash, CORE_NAME, slash, "bios",
            retro_system_directory, slash, CORE_NAME, slash, "roms");
   else
      snprintf(tmp_dir, sizeof(tmp_dir), "%s", g_rom_dir);

   if (cmd_rom_dir[0] && strcmp(g_rom_dir, cmd_rom_dir))
   {
      strcat(tmp_dir, ";");
      strcat(tmp_dir, cmd_rom_dir);
   }

   Add_Option((char*)(tmp_dir));
}


//============================================================
//  main
//============================================================

static int execute_game(char *path)
{
   char tmp_dir[4096];
   int gameRot     = 0;
   int driverIndex = 0;
   bool sole_system_media = false;
   FirstTimeUpdate = 1;
   memcard_size = 0;

   /* Find if the driver exists for MgameName.
    * If not, check if a driver exists for MsystemName.
    * If not, a core built with a single machine treats the content as that machine's media. */
   if (getGameInfo(MgameName, &gameRot, &driverIndex, &arcade) == 0)
   {
      log_cb(RETRO_LOG_ERROR, "Driver not found: %s\n", MgameName);
      if (getGameInfo(MsystemName, &gameRot, &driverIndex, &arcade) == 0)
      {
         const char *sole = sole_system_name();

         log_cb(RETRO_LOG_ERROR, "System not found: %s\n", MsystemName);
         if (sole && getGameInfo(sole, &gameRot, &driverIndex, &arcade))
         {
            snprintf(MsystemName, sizeof(MsystemName), "%s", sole);
            sole_system_media = true;
            log_cb(RETRO_LOG_INFO, "Content is media for %s, the only system in this core\n", sole);
         }
      }
   }

   /* Handle case where Arcade game exists and game on a System also. */
   if (arcade == true)
   {
      log_cb(RETRO_LOG_DEBUG, "System not found: %s\n", MsystemName);
      if (getGameInfo(MsystemName, &gameRot, &driverIndex, &arcade) != 0)
         arcade = false;
   }

   log_cb(RETRO_LOG_DEBUG, "Creating frontend for game: %s\n", MgameName);
   log_cb(RETRO_LOG_DEBUG, "Softlists: %d\n", softlist_enable);

   Set_Default_Option();
   Set_Rotation_Option(gameRot);
   Set_Path_Option();

   if (!boot_to_osd_enable && g_rom_dir[0])
   {
      if (sole_system_media)
      {
         char media[64];
         char card[64];
         const game_driver &driver = driver_list::driver(driverIndex);

#ifdef __EMSCRIPTEN__
         adopt_loose_roms(driver, g_rom_dir);
#endif
         Add_Option(MsystemName);
         Add_Option(media_switch_for_file(driver, gameName, media, sizeof(media)) ? media : mediaType);
         Add_Option(gameName);
         if (memcard_prepare(driver, card, sizeof(card)))
         {
            Add_Option(card);
            Add_Option(memcard_path);
         }
      }
      else if (softlist_enable)
      {
         if (!arcade)
         {
            /* Must have valid system name for adding it */
            if (getGameInfo(MsystemName, &gameRot, &driverIndex, &arcade))
               Add_Option(MsystemName);

            if (!boot_to_bios_enable)
            {
               if (!softlist_auto)
                  Add_Option((char*)mediaType);
               Add_Option(MgameName);
            }
         }
         else
            Add_Option(MgameName);
      }
      else
      {
         if (!strcmp(mediaType, "-rom"))
            Add_Option(MgameName);
         else
         {
            Add_Option(MsystemName);
            Add_Option((char*)mediaType);
            Add_Option((char*)gameName);
         }
      }
   }
   else if (MgamePath[0])
   {
      Add_Option((char*)("-rompath"));
      snprintf(tmp_dir, sizeof(tmp_dir), "%s;%s", MgamePath, MparentPath);
      Add_Option((char*)(tmp_dir));
   }

   return 0;
}

static int loadcmdfile(char *argv)
{
   std::string contents;

   if (retro_vfs_interface_ptr && libretro_vfs_read_whole_file(argv, contents))
   {
      size_t eol = contents.find_first_of("\r\n");
      if (eol != std::string::npos)
         contents.erase(eol);

      snprintf(CMDFILE, sizeof(CMDFILE), "%s", contents.c_str());
      return 1;
   }

   std::ifstream cmdfile(argv);
   std::string cmdstr;

   if (cmdfile.is_open())
   {
      std::getline(cmdfile, cmdstr);
      cmdfile.close();

      snprintf(CMDFILE, sizeof(CMDFILE), "%s", cmdstr.c_str());
      return 1;
   }

   return 0;
}

static void parse_cmdline(const char *argv)
{
   int c,c2;
   char buffer[4096];
   enum states
   {
      DULL,
      IN_WORD,
      IN_STRING
   } state = DULL;
   char *p  = NULL;
   char *p2 = NULL;
   char *start_of_word = NULL;

   ARGUC = 0;

   strcpy(buffer, argv);
   strcat(buffer, " \0");

   for (p = buffer; *p != '\0'; p++)
   {
      c = (unsigned char) *p; /* convert to unsigned char for is* functions */

      switch (state)
      {
         case DULL:
            /* not in a word, not in a double quoted string */

            if (isspace(c)) /* still not in a word, so ignore this char */
               continue;

            /* not a space -- if it's a double quote we go to IN_STRING, else to IN_WORD */
            if (c == '"')
            {
               state = IN_STRING;
               start_of_word = p + 1; /* word starts at *next* char, not this one */
               continue;
            }
            state = IN_WORD;
            start_of_word = p; /* word starts here */
            continue;

         case IN_STRING:
            /* we're in a double quoted string, so keep going until we hit a close " */
            if (c == '"')
            {
               /* word goes from start_of_word to p-1 */
               if (ARGUC < ARGC_SIZE)
               {
                  for (c2 = 0, p2 = start_of_word; p2 < p && c2 < RETRO_PATH_MAX - 1; p2++, c2++)
                     ARGUV[ARGUC][c2] = (unsigned char)*p2;
                  ARGUV[ARGUC][c2] = '\0';
                  ARGUC++;
               }

               state = DULL; /* back to "not in word, not in string" state */
            }
            continue; /* either still IN_STRING or we handled the end above */

         case IN_WORD:
            /* we're in a word, so keep going until we get to a space */
            if (isspace(c))
            {
               /* word goes from start_of_word to p-1 */
               if (ARGUC < ARGC_SIZE)
               {
                  for (c2 = 0, p2 = start_of_word; p2 < p && c2 < RETRO_PATH_MAX - 1; p2++, c2++)
                     ARGUV[ARGUC][c2] = (unsigned char)*p2;
                  ARGUV[ARGUC][c2] = '\0';
                  ARGUC++;
               }

               state = DULL; /* back to "not in word, not in string" state */
            }
            continue; /* either still IN_WORD or we handled the end above */
      }
   }
}

static int execute_game_cmd(char *path)
{
   unsigned i;
   unsigned ARGUX;
   int driverIndex = 0;
   int gameRot     = 0;
   bool CreateConf = (!strcmp(ARGUV[0], "-cc") || !strcmp(ARGUV[0], "-createconfig")) ? 1 : 0;
   bool Only1Arg   = (ARGUC == 1) ? 1 : 0;
   bool Mamecmdopt = (strcmp(ARGUV[0], CORE_NAME) == 0) ? 1 : 0;

   if (!Only1Arg)
      CreateConf = (!strcmp(ARGUV[1], "-cc") || !strcmp(ARGUV[1], "-createconfig")) ? 1 : 0;

   FirstTimeUpdate = 1;

   /* Search for rompath in order to append it to global rompath */
   for (i = 0; i < ARGUC; i++)
   {
      if (!strcmp(ARGUV[i], "-rp") || !strcmp(ARGUV[i], "-rompath"))
         strcpy(cmd_rom_dir, ARGUV[i + 1]);
   }

   ARGUX = (ARGUC > 0) ? ARGUC - 1 : ARGUC;
   /* Make sure the game path is not a "rompath" */
   if (ARGUC > 0 && ARGUX > 0)
   {
      if (!strcmp(ARGUV[ARGUX - 1], "-rp") || !strcmp(ARGUV[ARGUX - 1], "-rompath"))
         ARGUX = ARGUX - 2;
   }

   /* split the path to directory and the name without the zip extension */
   const char *path_arg = Only1Arg ? path : ARGUV[ARGUX];
   if (path_arg[0] && parsePath(path_arg, MgamePath, MgameName) == 0)
   {
      log_cb(RETRO_LOG_WARN, "Parse path failed: \"%s\"\n", path_arg);
      strcpy(MgameName, path_arg);
   }

   if (Only1Arg)
   {
      /* split the path to directory and the name without the zip extension */
      if (parseSystemName(path, MsystemName) == 0)
      {
         log_cb(RETRO_LOG_WARN, "Parse systemname failed: \"%s\"\n", path);
         strcpy(MsystemName, path);
      }
   }

   /* Find the game info. Exit if game driver was not found. */
   const char *game_arg = Only1Arg ? MgameName : ARGUV[0];
   if (game_arg[0] && getGameInfo(game_arg, &gameRot, &driverIndex, &arcade) == 0)
   {
      /* handle -cc/-createconfig case */
      if (CreateConf)
      {
         log_cb(RETRO_LOG_INFO, "Create config: \"%s\"\n", CORE_NAME);
      }
      else
      {
         log_cb(RETRO_LOG_WARN, "Game not found: \"%s\"\n", game_arg);

         if (Only1Arg)
         {
            /* test if system exist (based on parent path) */
            if (getGameInfo(MsystemName, &gameRot, &driverIndex, &arcade) == 0)
            {
               log_cb(RETRO_LOG_ERROR, "Driver not found: \"%s\"\n", MsystemName);
            }
         }
      }
   }

   if (Only1Arg)
   {
      /* handle case where Arcade game exist and game on a System also */
      if (arcade)
      {
         /* test system */
         if (getGameInfo(MsystemName, &gameRot, &driverIndex, &arcade) == 0)
         {
            log_cb(RETRO_LOG_ERROR, "System not found: \"%s\"\n", MsystemName);
         }
         else
         {
            log_cb(RETRO_LOG_INFO, "System found: \"%s\"\n", MsystemName);
            arcade = false;
         }
      }
   }

   Set_Default_Option();
   Set_Rotation_Option(gameRot);
   Set_Path_Option();

   if (Only1Arg)
   {
      /* Assume arcade/mess rom with full path or -cc */
      if (CreateConf)
         Add_Option((char*)"-createconfig");
      else
      {
         log_cb(RETRO_LOG_DEBUG, "System: %s, game: %s\n", MsystemName, MgameName);

         int num = driver_list::find(MsystemName);

         if (!arcade && (num != -1) && (strcmp(MsystemName, MgameName) != 0))
            Add_Option(MsystemName);
         Add_Option(MgameName);
      }
   }
   else
   {
      unsigned i_start = (Mamecmdopt) ? 1 : 0;
      char arg[1024];
      bool skip_rompath = false;

      for (i = i_start; i < ARGUC; i++)
      {
         arg[0] = '\0';

         if (skip_rompath)
         {
            skip_rompath = false;
            continue;
         }
         else if (!mame_paths_enable
               && !strcmp(ARGUV[i], "-rp")
               && cmd_rom_dir[0])
         {
            skip_rompath = true;
            continue;
         }

         /* Prepend content path to cmd relative content path */
         if (     strstr(ARGUV[i], ".")
               && !strstr(ARGUV[i], ":")
               && ARGUV[i][0] != slash
               && !strstr(ARGUV[i], g_rom_dir)
               && i > 0
               && ARGUV[i-1][0] == '-')
         {
            strcpy(arg, g_rom_dir);
            strcat(arg, slash_str);
            strcat(arg, ARGUV[i]);
         }
         else
            strcpy(arg, ARGUV[i]);

         Add_Option(arg);
      }
   }

   return 0;
}

int mmain2(int argc, const char *argv)
{
   unsigned i = 0;
   int result = 0;
   osd_options options;

   strcpy(gameName, argv);
   Extract_AllPath(gameName);

   // handle cmd file
   if (strlen(gameName) >= strlen("cmd"))
   {
      if (!core_stricmp(&gameName[strlen(gameName)-strlen("cmd")], "cmd"))
         i = loadcmdfile(gameName);
   }

   if (i == 1 && CMDFILE[0])
   {
      parse_cmdline(CMDFILE);
      log_cb(RETRO_LOG_INFO, "Starting game from cmd: \"%s\"\n", CMDFILE);
      result = execute_game_cmd(ARGUV[ARGUC-1]);
   }
   else if (gameName[0] && fexists(gameName))
   {
      log_cb(RETRO_LOG_INFO, "Starting game: \"%s\"\n", gameName);
      result = execute_game(gameName);
   }
   else
   {
      char argv_trimmed[RETRO_PATH_MAX];

      argv_trimmed[0] = '\0';

      if (argv[0])
      {
         char argv_first[RETRO_PATH_MAX];
         char a[RETRO_PATH_MAX];
         const char *first = NULL;

         strcpy(argv_first, argv);
         first = strtok(argv_first, " ");

         /* Ignore first argument if 'mame' */
         if (first && core_filename_ends_with(first, CORE_NAME))
         {
            const char *a_temp = NULL;
            a_temp = strstr(argv, " ");
            if (a_temp[1])
               a_temp++;
            strcpy(a, a_temp);
         }
         else if (first)
         {
            const char *arg_ptr = strchr(argv, ' ');
            extract_basename(a, first, sizeof(a));
            if (arg_ptr)
               strcat(a, arg_ptr);
         }

         strcpy(argv_trimmed, (a[0]) ? a : argv);
      }

      parse_cmdline(argv_trimmed);
      log_cb(RETRO_LOG_INFO, "Starting game from command line: \"%s\"\n", argv_trimmed);
      result = execute_game_cmd(argv_trimmed);
   }

   if (result < 0)
      return result;

   for (i = 0; i < ARGC_SIZE; i++)
      xargv_cmd[i] = NULL;

   if (XARGC)
   {
      log_cb(RETRO_LOG_DEBUG, "Parameters:\n");

      for (i = 0; i < XARGC; i++)
      {
         xargv_cmd[i] = (char*)(XARGV[i]);
         log_cb(RETRO_LOG_DEBUG, "  %s\n", XARGV[i]);
      }
   }

   // launch mmain from retromain
   result = mmain(XARGC, (char **)xargv_cmd);

   return result/*==0?0:1*/;
}
