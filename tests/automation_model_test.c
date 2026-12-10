#include "automation_model.h"
#include <assert.h>
#include <stdio.h>

int main(void)
{
    automation_rule_t rule={.trigger=AUTO_TEMP_HIGH,.threshold=280,.view=1,
        .rgb={.mode=RGB_STATIC,.color={255,120,0},.brightness=15,.seconds=10}};
    assert(automation_rule_valid(&rule));
    auto_edge_t edge={0};
    auto_input_t input={.environment_valid=true,.temperature=282};
    assert(!automation_step(&rule,&edge,&input,0));
    assert(!automation_step(&rule,&edge,&input,1999));
    assert(automation_step(&rule,&edge,&input,2000));
    assert(!automation_step(&rule,&edge,&input,2500));
    input.temperature=275;
    assert(!automation_step(&rule,&edge,&input,3000));
    input.temperature=282;
    assert(!automation_step(&rule,&edge,&input,5500));
    input.temperature=269;
    assert(!automation_step(&rule,&edge,&input,6000));
    input.temperature=282;
    assert(!automation_step(&rule,&edge,&input,6500));
    input.environment_valid=false;
    assert(!automation_step(&rule,&edge,&input,8500));
    input.environment_valid=true;
    assert(!automation_step(&rule,&edge,&input,9000));
    assert(automation_step(&rule,&edge,&input,11000));
    rule.trigger=AUTO_STA_DOWN; edge=(auto_edge_t){0};
    input.sta_online=false;
    assert(!automation_step(&rule,&edge,&input,0));
    assert(!automation_step(&rule,&edge,&input,4999));
    assert(automation_step(&rule,&edge,&input,5000));
    rule.rgb.seconds=100;
    assert(!automation_rule_valid(&rule));
    puts("PASS automation trigger dwell, hysteresis, stale data and bounded actions");
}
