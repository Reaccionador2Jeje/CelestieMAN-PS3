#pragma once
#include <stddef.h>
int update_check(void);
int update_download(void);
int update_is_available(void);
const char *update_latest_version(void);
const char *update_status(void);

const char *update_installed_version(void);
