/* settings.h - Cruor's page in Hearth's F10 menu, kept in step with Cruor-settings.txt */
#pragma once
#include <wchar.h>
#include "hearth_sdk.h"

/* settingsPath: full path of Cruor-settings.txt (in Hearth's Config\Cruor folder) */
int cruor_settings_register(const HearthSettingsApiV1 *api, const wchar_t *settingsPath, HearthLogFn log);
int cruor_settings_test_stream(void);           /* Debug mode on and its Spray switched on */
int cruor_settings_take_clicks(int which);      /* new clicks of 0 = Clear, 1 = Blood on/off (and forgets them) */
