/*
 * bfttf.c
 *
 * Copyright (c) 2018, simontime.
 * Copyright (c) 2020-2026, DarkMatterCore <pabloacurielz@gmail.com>.
 * Modified 2026 for NXExtract by zKinqJustin: use HOS pl:u shared fonts directly
 * for fast, zero-heap, HOS 23.x-compatible font loading before title initialization.
 *
 * This file is part of NXExtract (derived from nxdumptool, GPL-3.0).
 */

#include <core/nxdt_utils.h>
#include <core/bfttf.h>

static Mutex g_bfttfMutex = 0;
static bool g_bfttfInterfaceInit = false;
static bool g_plInitialized = false;

static const PlSharedFontType g_plFontMap[BfttfFontType_Count] = {
    [BfttfFontType_Standard]             = PlSharedFontType_Standard,
    [BfttfFontType_NintendoExt]          = PlSharedFontType_NintendoExt,
    [BfttfFontType_Korean]               = PlSharedFontType_KO,
    [BfttfFontType_ChineseSimplified]    = PlSharedFontType_ChineseSimplified,
    [BfttfFontType_ExtChineseSimplified] = PlSharedFontType_ExtChineseSimplified,
    [BfttfFontType_ChineseTraditional]   = PlSharedFontType_ChineseTraditional
};

static PlFontData g_sharedFonts[BfttfFontType_Count] = {0};
static bool g_sharedFontLoaded[BfttfFontType_Count] = {false};

bool bfttfInitialize(void)
{
    bool ret = false;

    SCOPED_LOCK(&g_bfttfMutex)
    {
        ret = g_bfttfInterfaceInit;
        if (ret) break;

        Result rc = plInitialize(PlServiceType_User);
        if (R_FAILED(rc))
        {
            LOG_MSG_ERROR("plInitialize(PlServiceType_User) failed! (0x%X).", rc);
            break;
        }
        g_plInitialized = true;

        u32 loaded = 0;
        for (u32 i = 0; i < BfttfFontType_Count; i++)
        {
            memset(&(g_sharedFonts[i]), 0, sizeof(PlFontData));
            g_sharedFontLoaded[i] = false;

            rc = plGetSharedFontByType(&(g_sharedFonts[i]), g_plFontMap[i]);
            if (R_SUCCEEDED(rc) && g_sharedFonts[i].address && g_sharedFonts[i].size > 0)
            {
                g_sharedFontLoaded[i] = true;
                loaded++;
            } else {
                LOG_MSG_WARNING("plGetSharedFontByType failed for font %u (0x%X).", i, rc);
            }
        }

        ret = g_bfttfInterfaceInit = (loaded > 0);
        if (ret)
        {
            LOG_MSG_INFO("Loaded %u Switch shared font(s) via pl:u.", loaded);
        } else {
            LOG_MSG_ERROR("No Switch shared fonts could be loaded via pl:u!");
        }
    }

    return ret;
}

void bfttfExit(void)
{
    SCOPED_LOCK(&g_bfttfMutex)
    {
        for (u32 i = 0; i < BfttfFontType_Count; i++)
        {
            memset(&(g_sharedFonts[i]), 0, sizeof(PlFontData));
            g_sharedFontLoaded[i] = false;
        }

        if (g_plInitialized)
        {
            plExit();
            g_plInitialized = false;
        }

        g_bfttfInterfaceInit = false;
    }
}

bool bfttfGetFontByType(BfttfFontData *font_data, BfttfFontType font_type)
{
    if (!font_data || font_type >= BfttfFontType_Count)
    {
        LOG_MSG_ERROR("Invalid parameters!");
        return false;
    }

    bool ret = false;

    SCOPED_LOCK(&g_bfttfMutex)
    {
        if (!g_bfttfInterfaceInit || !g_sharedFontLoaded[font_type] ||
            !g_sharedFonts[font_type].address || !g_sharedFonts[font_type].size)
        {
            break;
        }

        font_data->type    = font_type;
        font_data->size    = g_sharedFonts[font_type].size;
        font_data->address = g_sharedFonts[font_type].address;
        ret = true;
    }

    return ret;
}
