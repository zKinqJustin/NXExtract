/*
 * nxdt_log.h
 *
 * Copyright (c) 2020-2026, DarkMatterCore <pabloacurielz@gmail.com>.
 *
 * This file is part of nxdumptool (https://github.com/DarkMatterCore/nxdumptool).
 *
 * nxdumptool is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * nxdumptool is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#pragma once

#ifndef __NXDT_LOG_H__
#define __NXDT_LOG_H__

#ifdef __cplusplus
extern "C" {
#endif

#define LOG_LEVEL_DEBUG     0
#define LOG_LEVEL_INFO      1
#define LOG_LEVEL_WARNING   2
#define LOG_LEVEL_ERROR     3
#define LOG_LEVEL_NONE      4

#define LOG_LEVEL           LOG_LEVEL_DEBUG

#if (LOG_LEVEL >= LOG_LEVEL_DEBUG) && (LOG_LEVEL < LOG_LEVEL_NONE)

#define LOG_MSG_GENERIC(level, fmt, ...)                    logWriteFormattedStringToLogFile(level, __FILE__, __LINE__, __PRETTY_FUNCTION__, fmt, ##__VA_ARGS__)
#define LOG_MSG_BUF_GENERIC(dst, dst_size, level, fmt, ...) logWriteFormattedStringToBuffer(dst, dst_size, level, __FILE__, __LINE__, __PRETTY_FUNCTION__, fmt, ##__VA_ARGS__)
#define LOG_DATA_GENERIC(data, data_size, level, fmt, ...)  logWriteBinaryDataToLogFile(data, data_size, level, __FILE__, __LINE__, __PRETTY_FUNCTION__, fmt, ##__VA_ARGS__)

#if LOG_LEVEL == LOG_LEVEL_DEBUG
#define LOG_MSG_DEBUG(fmt, ...)                             LOG_MSG_GENERIC(LOG_LEVEL_DEBUG, fmt, ##__VA_ARGS__)
#define LOG_MSG_BUF_DEBUG(dst, dst_size, fmt, ...)          LOG_MSG_BUF_GENERIC(dst, dst_size, LOG_LEVEL_DEBUG, fmt, ##__VA_ARGS__)
#define LOG_DATA_DEBUG(data, data_size, fmt, ...)           LOG_DATA_GENERIC(data, data_size, LOG_LEVEL_DEBUG, fmt, ##__VA_ARGS__)
#else
#define LOG_MSG_DEBUG(fmt, ...)                             do {} while(0)
#define LOG_MSG_BUF_DEBUG(dst, dst_size, fmt, ...)          do {} while(0)
#define LOG_DATA_DEBUG(data, data_size, fmt, ...)           do {} while(0)
#endif

#if LOG_LEVEL <= LOG_LEVEL_INFO
#define LOG_MSG_INFO(fmt, ...)                              LOG_MSG_GENERIC(LOG_LEVEL_INFO, fmt, ##__VA_ARGS__)
#define LOG_MSG_BUF_INFO(dst, dst_size, fmt, ...)           LOG_MSG_BUF_GENERIC(dst, dst_size, LOG_LEVEL_INFO, fmt, ##__VA_ARGS__)
#define LOG_DATA_INFO(data, data_size, fmt, ...)            LOG_DATA_GENERIC(data, data_size, LOG_LEVEL_INFO, fmt, ##__VA_ARGS__)
#else
#define LOG_MSG_INFO(fmt, ...)                              do {} while(0)
#define LOG_MSG_BUF_INFO(dst, dst_size, fmt, ...)           do {} while(0)
#define LOG_DATA_INFO(data, data_size, fmt, ...)            do {} while(0)
#endif

#if LOG_LEVEL <= LOG_LEVEL_WARNING
#define LOG_MSG_WARNING(fmt, ...)                           LOG_MSG_GENERIC(LOG_LEVEL_WARNING, fmt, ##__VA_ARGS__)
#define LOG_MSG_BUF_WARNING(dst, dst_size, fmt, ...)        LOG_MSG_BUF_GENERIC(dst, dst_size, LOG_LEVEL_WARNING, fmt, ##__VA_ARGS__)
#define LOG_DATA_WARNING(data, data_size, fmt, ...)         LOG_DATA_GENERIC(data, data_size, LOG_LEVEL_WARNING, fmt, ##__VA_ARGS__)
#else
#define LOG_MSG_WARNING(fmt, ...)                           do {} while(0)
#define LOG_MSG_BUF_WARNING(dst, dst_size, fmt, ...)        do {} while(0)
#define LOG_DATA_WARNING(data, data_size, fmt, ...)         do {} while(0)
#endif

#if LOG_LEVEL <= LOG_LEVEL_ERROR
#define LOG_MSG_ERROR(fmt, ...)                             LOG_MSG_GENERIC(LOG_LEVEL_ERROR, fmt, ##__VA_ARGS__)
#define LOG_MSG_BUF_ERROR(dst, dst_size, fmt, ...)          LOG_MSG_BUF_GENERIC(dst, dst_size, LOG_LEVEL_ERROR, fmt, ##__VA_ARGS__)
#define LOG_DATA_ERROR(data, data_size, fmt, ...)           LOG_DATA_GENERIC(data, data_size, LOG_LEVEL_ERROR, fmt, ##__VA_ARGS__)
#else
#define LOG_MSG_ERROR(fmt, ...)                             do {} while(0)
#define LOG_MSG_BUF_ERROR(dst, dst_size, fmt, ...)          do {} while(0)
#define LOG_DATA_ERROR(data, data_size, fmt, ...)           do {} while(0)
#endif

void logWriteStringToLogFile(const char *src);

__attribute__((format(printf, 5, 6))) void logWriteFormattedStringToLogFile(u8 level, const char *file_name, int line, const char *func_name, const char *fmt, ...);

__attribute__((format(printf, 7, 8))) void logWriteFormattedStringToBuffer(char **dst, size_t *dst_size, u8 level, const char *file_name, int line, const char *func_name, const char *fmt, ...);

__attribute__((format(printf, 7, 8))) void logWriteBinaryDataToLogFile(const void *data, size_t data_size, u8 level, const char *file_name, int line, const char *func_name, const char *fmt, ...);

void logFlushLogFile(void);

void logCloseLogFile(void);

char *logGetLastMessage(void);

void logControlMutex(bool lock);

#else

#define LOG_MSG_GENERIC(level, fmt, ...)                    do {} while(0)
#define LOG_MSG_BUF_GENERIC(dst, dst_size, level, fmt, ...) do {} while(0)
#define LOG_DATA_GENERIC(data, data_size, level, fmt, ...)  do {} while(0)

#define LOG_MSG_DEBUG(fmt, ...)                             do {} while(0)
#define LOG_MSG_BUF_DEBUG(dst, dst_size, fmt, ...)          do {} while(0)
#define LOG_DATA_DEBUG(data, data_size, fmt, ...)           do {} while(0)

#define LOG_MSG_INFO(fmt, ...)                              do {} while(0)
#define LOG_MSG_BUF_INFO(dst, dst_size, fmt, ...)           do {} while(0)
#define LOG_DATA_INFO(data, data_size, fmt, ...)            do {} while(0)

#define LOG_MSG_WARNING(fmt, ...)                           do {} while(0)
#define LOG_MSG_BUF_WARNING(dst, dst_size, fmt, ...)        do {} while(0)
#define LOG_DATA_WARNING(data, data_size, fmt, ...)         do {} while(0)

#define LOG_MSG_ERROR(fmt, ...)                             do {} while(0)
#define LOG_MSG_BUF_ERROR(dst, dst_size, fmt, ...)          do {} while(0)
#define LOG_DATA_ERROR(data, data_size, fmt, ...)           do {} while(0)

#define logWriteStringToLogFile(...)                        do {} while(0)
#define logWriteFormattedStringToLogFile(...)               do {} while(0)
#define logWriteFormattedStringToBuffer(...)                do {} while(0)
#define logWriteBinaryDataToLogFile(...)                    do {} while(0)
#define logFlushLogFile(...)                                do {} while(0)
#define logCloseLogFile(...)                                do {} while(0)
#define logGetLastMessage(...)                              NULL
#define logControlMutex(...)                                do {} while(0)

#endif

#ifdef __cplusplus
}
#endif

#endif
