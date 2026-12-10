#include "automation_model.h"

bool automation_rule_valid(const automation_rule_t *rule)
{
    if (rule->trigger==AUTO_OFF) return true;
    if (rule->trigger>AUTO_STA_DOWN || rule->view>4 || rule->rgb.mode!=RGB_STATIC ||
        rule->rgb.brightness<1 || rule->rgb.brightness>25 || rule->rgb.seconds<5 || rule->rgb.seconds>60) return false;
    if (rule->trigger==AUTO_TEMP_HIGH) return rule->threshold<=600;
    if (rule->trigger==AUTO_HUMIDITY_HIGH) return rule->threshold<=1000;
    return rule->threshold==0;
}

bool automation_step(const automation_rule_t *rule,auto_edge_t *edge,const auto_input_t *input,uint64_t now)
{
    bool valid, entered, cleared;
    switch (rule->trigger) {
    case AUTO_TEMP_HIGH:
        valid=input->environment_valid;
        entered=input->temperature>=rule->threshold;
        cleared=input->temperature<=(int)rule->threshold-10;
        break;
    case AUTO_HUMIDITY_HIGH:
        valid=input->environment_valid;
        entered=input->humidity>=rule->threshold;
        cleared=input->humidity<=(int)rule->threshold-30;
        break;
    case AUTO_COLOR_RED:
        valid=input->color_valid;
        entered=input->color_red;
        cleared=!entered;
        break;
    case AUTO_STA_DOWN:
        valid=true;
        entered=!input->sta_online;
        cleared=!entered;
        break;
    default: return false;
    }
    if (valid && cleared) edge->latched=false;
    if (!valid || !entered || edge->latched) { edge->tracking=false; return false; }
    if (!edge->tracking) { edge->tracking=true; edge->since=now; }
    const uint64_t dwell=rule->trigger==AUTO_STA_DOWN ? 5000 : 2000;
    if (now-edge->since<dwell) return false;
    edge->tracking=false;
    edge->latched=true;
    return true;
}
