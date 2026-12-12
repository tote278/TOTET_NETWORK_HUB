#pragma once
#include "config_manager.h"

#define HUB_SESSION_SECONDS 1800
#define HUB_TOKEN_LEN 64
#define HUB_CSRF_LEN 48
bool security_valid_password(const char *password);
bool security_set_password(hub_config_t *candidate, const char *password);
bool security_check_password(const hub_config_t *config, const char *password);
uint32_t security_hash_measurement_us(void);
bool security_login_allowed(void);
void security_login_failed(void);
void security_bridge_open(void);
void security_bridge_close(void);
bool security_bridge_matches(const char *token);
const char *security_bridge_token(void);
void security_open(void);
void security_close(void);
bool security_session_matches(const char *token);
bool security_csrf_matches(const char *token);
const char *security_csrf(void);
const char *security_session(void);

