#pragma once

#ifndef FIND_CONFIG
#error Please include find_config.hpp instead of config_def.hpp or config.hpp!
#endif

#ifndef CMP_NAME
#define CMP_NAME "mgu"
#endif
#ifndef APP_NAME
#define APP_NAME "<no app name found, define APP_NAME in config.hpp!>"
#endif
#ifndef APP_NAME_FULL
#define APP_NAME_FULL "<no full app name found, define APP_NAME_FULL in config.hpp!>"
#endif
#ifndef APP_HTTP_USERAGENT
#define APP_HTTP_USERAGENT (APP_NAME "/" VERSION_STRING)
#endif

#ifndef APP_ID
#define APP_ID          (CMP_NAME ":" APP_NAME)
#endif

#ifndef APP_ID_FULL
#define APP_ID_FULL "com.example." APP_NAME
#endif

#ifndef STUDIO_NAME
#define STUDIO_NAME "Mediocre Games United"
#endif

#ifndef GIT_COMMIT
#define GIT_COMMIT "unknown"
#endif
#ifndef BUILD_TIME
#define BUILD_TIME "unknown date"
#endif

#define STR_X(v) #v
#define STR(v) STR_X(v)
#define BUILD_STRING STR(GIT_COMMIT) "@" STR(BUILD_TIME)



#ifndef VERSION_MAJOR
#define VERSION_MAJOR 0
#endif
#ifndef VERSION_MINOR
#define VERSION_MINOR 1
#endif
#ifndef VERSION_PATCH
#define VERSION_PATCH 0
#endif


#ifdef EDITOR
#define VERSION_TYPE "editor"
#else
#ifdef STABLE
#define VERSION_TYPE "stable"
#else
#ifdef BETA
#define VERSION_TYPE "beta"
#else
#ifdef RELEASE
#define VERSION_TYPE "release"
#endif
#endif
#endif
#endif

#ifndef VERSION_TYPE
#define VERSION_TYPE "unknown"
#endif

#define VERSION_STRING "v" STR(VERSION_MAJOR) "." STR(VERSION_MINOR) "." STR(VERSION_PATCH) "-" VERSION_TYPE

#define FULL_VERSION_STRING VERSION_STRING "  -  " BUILD_STRING

