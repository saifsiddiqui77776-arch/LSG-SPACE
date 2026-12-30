#pragma once
#include <android/log.h>

#define LSG_INFO(...) __android_log_print(ANDROID_LOG_INFO, "LSGSpace", __VA_ARGS__)
#define LSG_ERROR(...) __android_log_print(ANDROID_LOG_ERROR, "LSGSpace", __VA_ARGS__)
