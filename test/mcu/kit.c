/**
 * @file    kit.c
 * @brief   MCU 体积验收：只开 Button / Input / Checkbox 的最小 Kit 应用。
 *
 * `build.sh kit` 用这个页面测最小子集；`build.sh kit-full` 把同一个页面换成
 * `ql_kit_register_all()` 全量 Kit。两次 `size` 的差值就是"多带的控件"成本。
 *
 * 显式 `ql_widget_register(&ql_kit_xxx)` 而不是 register_all，是为了让
 * `-ffunction-sections -fdata-sections -Wl,--gc-sections` 能把同一 .c 里
 * 没用的行为（Switch/Tabs/Radio/...）真正裁掉。
 */
#include <stdint.h>
#include <stdio.h>

#include <qlgl/qlgl.h>

#include "ql_kit.h"
#include "ui_mcu_kit.h"

int main(void)
{
    if (qlgl_init() != QL_OK)
        return 1;

#if defined(QL_KIT_FULL) && QL_KIT_FULL
    if (ql_kit_register_all() != QL_OK)
        return 2;
#else
    if (ql_widget_register(&ql_kit_button) != QL_OK)
        return 2;
    if (ql_widget_register(&ql_kit_input) != QL_OK)
        return 2;
    if (ql_widget_register(&ql_kit_checkbox) != QL_OK)
        return 2;
#endif

    QLUIRoot *ui = ql_ui_build(&ui_mcu_kit_doc);
    if (ui == NULL)
        return 3;

    ql_ui_layout(ui, 240, 160);

    QLWidget *btn = ql_widget_bind(ui, "btn");
    QLWidget *inp = ql_widget_bind(ui, "inp");
    QLWidget *chk = ql_widget_bind(ui, "chk");
    const int ok = (btn != NULL && inp != NULL && chk != NULL);

    ql_widget_destroy(chk);
    ql_widget_destroy(inp);
    ql_widget_destroy(btn);
    ql_ui_free(ui);
    qlgl_shutdown();
    return ok ? 0 : 4;
}
