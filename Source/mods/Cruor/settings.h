/* settings.h - Cruor's page in Hearth's F10 menu, kept in step with Cruor-settings.txt */
#pragma once
#include <wchar.h>
#include "hearth_sdk.h"

/* settingsPath: full path of Cruor-settings.txt (in Hearth's Config\Cruor folder) */
int cruor_settings_register(const HearthSettingsApiV1 *api, const wchar_t *settingsPath, HearthLogFn log);
int cruor_settings_test_stream(void);           /* "Test blood stream" switch */
unsigned cruor_settings_key(int which);         /* 0 = clear blood, 1 = blood on/off (Hearth key value) */
