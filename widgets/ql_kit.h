/**
 * @file    ql_kit.h
 * @brief   官方 Widget Kit（第一方 Widget 包）：Button / Switch / Tabs。
 *
 * 官方和第三方走同一套 `QLWidget` 运行时与 manifest，这里没有特殊 API 层：
 * 应用只需要 `ql_kit_register_all()`，然后 `ql_widget_bind(ui, "id")`。
 *
 * 模板约定（class 名）：
 *
 *   Button:
 *     <div class="ql-button">保存</div>
 *     可选：<div class="ql-button-label">…</div>（有子结构时用来放文案）
 *
 *   Switch:
 *     <div class="ql-switch"><div class="ql-switch-knob"></div></div>
 *
 *   Tabs:
 *     <div class="ql-tabs">
 *       <div class="ql-tab">One</div>      ← 任意深度，按 DOM 顺序
 *       <div class="ql-panel">…</div>     ← 与 tab 一一对应
 *     </div>
 *
 * 状态样式用构建期变体（`:checked` / `:disabled`）；Tabs 面板的显隐走
 * `ql_ui_node_set_hidden()`，不需要运行期建删。
 */
#ifndef QLGL_KIT_H
#define QLGL_KIT_H

#include <qlgl/qlgl.h>

/* 注册 Kit 里的全部 Widget；幂等，通常在 qlgl_init() 之后调用一次 */
QLErr ql_kit_register_all(void);

#define QL_KIT_BUTTON_CLASS     "ql-button"
#define QL_KIT_BUTTON_LABEL     "ql-button-label"
#define QL_KIT_SWITCH_CLASS     "ql-switch"
#define QL_KIT_SWITCH_KNOB      "ql-switch-knob"
#define QL_KIT_TABS_CLASS       "ql-tabs"
#define QL_KIT_TAB_CLASS        "ql-tab"
#define QL_KIT_PANEL_CLASS      "ql-panel"
#define QL_KIT_INPUT_CLASS      "ql-input"
#define QL_KIT_INPUT_CONTROL    "ql-input-control"
#define QL_KIT_SELECT_CLASS     "ql-select"
#define QL_KIT_SELECT_CONTROL   "ql-select-control"
#define QL_KIT_FORM_CLASS       "ql-form-field"
#define QL_KIT_FORM_LABEL       "ql-form-label"
#define QL_KIT_FORM_HELP        "ql-form-help"
#define QL_KIT_FORM_ERROR       "ql-form-error"
#define QL_KIT_DIALOG_CLASS     "ql-dialog"
#define QL_KIT_DIALOG_TITLE     "ql-dialog-title"
#define QL_KIT_TOAST_CLASS      "ql-toast"
#define QL_KIT_TOAST_TEXT       "ql-toast-text"
#define QL_KIT_ACCORDION_CLASS  "ql-accordion"
#define QL_KIT_ACCORDION_HEAD   "ql-accordion-head"
#define QL_KIT_ACCORDION_BODY   "ql-accordion-body"
#define QL_KIT_STEPPER_CLASS    "ql-stepper"
#define QL_KIT_STEPPER_DEC      "ql-stepper-dec"
#define QL_KIT_STEPPER_INC      "ql-stepper-inc"
#define QL_KIT_STEPPER_VALUE    "ql-stepper-value"
#define QL_KIT_PAGINATION_CLASS "ql-pagination"
#define QL_KIT_PAGE_CLASS       "ql-page"
#define QL_KIT_PAGE_PREV        "ql-page-prev"
#define QL_KIT_PAGE_NEXT        "ql-page-next"
#define QL_KIT_TABLE_CLASS      "ql-table"
#define QL_KIT_TABLE_ROW        "ql-row"
#define QL_KIT_MENU_CLASS       "ql-menu"
#define QL_KIT_MENU_BUTTON      "ql-menu-button"
#define QL_KIT_MENU_LIST        "ql-menu-list"
#define QL_KIT_MENU_ITEM        "ql-menu-item"
#define QL_KIT_SLIDER_CLASS     "ql-slider"
#define QL_KIT_SLIDER_FILL      "ql-slider-fill"
#define QL_KIT_CHECKBOX_CLASS   "ql-checkbox"
#define QL_KIT_CHECKBOX_BOX     "ql-checkbox-box"
#define QL_KIT_CHECKBOX_LABEL   "ql-checkbox-label"
#define QL_KIT_RADIO_CLASS      "ql-radio"
#define QL_KIT_RADIO_BOX        "ql-radio-box"
#define QL_KIT_RADIO_GROUP      "ql-radio-group"
#define QL_KIT_TEXTAREA_CLASS   "ql-textarea"
#define QL_KIT_ICONBUTTON_CLASS "ql-icon-button"
#define QL_KIT_LIST_CLASS       "ql-list"
#define QL_KIT_LIST_ITEM        "ql-list-item"
#define QL_KIT_PROGRESS_CLASS   "ql-progress"
#define QL_KIT_TOOLTIP_CLASS    "ql-tooltip"
#define QL_KIT_TOOLTIP_CONTENT  "ql-tooltip-content"
#define QL_KIT_CARD_CLASS       "ql-card"
#define QL_KIT_BADGE_CLASS      "ql-badge"
#define QL_KIT_DIVIDER_CLASS    "ql-divider"
#define QL_KIT_SPINNER_CLASS    "ql-spinner"

/* 单独注册/引用某个包（生成器就绪前，typed API 直接拿这些符号） */
extern const QLWidgetBehavior ql_kit_button;
extern const QLWidgetBehavior ql_kit_switch;
extern const QLWidgetBehavior ql_kit_tabs;

/* 表单三件套（ql_kit_form.c） */
QLErr ql_kit_form_register(void);
extern const QLWidgetBehavior ql_kit_input;
extern const QLWidgetBehavior ql_kit_select;
extern const QLWidgetBehavior ql_kit_formfield;

/* 浮层（ql_kit_overlay.c） */
QLErr ql_kit_overlay_register(void);
extern const QLWidgetBehavior ql_kit_dialog;
extern const QLWidgetBehavior ql_kit_toast;

/* 补全控件（ql_kit_more.c） */
QLErr ql_kit_more_register(void);
extern const QLWidgetBehavior ql_kit_accordion;
extern const QLWidgetBehavior ql_kit_stepper;
extern const QLWidgetBehavior ql_kit_pagination;

/* 数据控件（ql_kit_data.c） */
QLErr ql_kit_data_register(void);
extern const QLWidgetBehavior ql_kit_table;
extern const QLWidgetBehavior ql_kit_menu;
extern const QLWidgetBehavior ql_kit_slider;

/* M1 补全（ql_kit_m1.c） */
QLErr ql_kit_m1_register(void);
/* 运行期建删后重新收集 Item / Row 指针（P2 动态列表/表格） */
QLErr ql_kit_list_refresh(QLWidget *w);
QLErr ql_kit_table_refresh(QLWidget *w);

/* M2 控件（ql_kit_m2.c） */
QLErr ql_kit_m2_register(void);
extern const QLWidgetBehavior ql_kit_tree;
extern const QLWidgetBehavior ql_kit_datepicker;
extern const QLWidgetBehavior ql_kit_popover;
extern const QLWidgetBehavior ql_kit_vlist;
extern const QLWidgetBehavior ql_kit_imageviewer;
extern const QLWidgetBehavior ql_kit_formview;
extern const QLWidgetBehavior ql_kit_timepicker;
extern const QLWidgetBehavior ql_kit_commandpalette;

#define QL_KIT_TREE_CLASS       "ql-tree"
#define QL_KIT_TREE_ITEM        "ql-tree-item"
#define QL_KIT_TREE_CHILDREN    "ql-tree-children"
#define QL_KIT_DATEPICKER_CLASS "ql-datepicker"
#define QL_KIT_DP_TITLE         "ql-datepicker-title"
#define QL_KIT_DP_PREV          "ql-datepicker-prev"
#define QL_KIT_DP_NEXT          "ql-datepicker-next"
#define QL_KIT_DP_CELL          "ql-datepicker-cell"
#define QL_KIT_POPOVER_CLASS    "ql-popover"
#define QL_KIT_POPOVER_TRIGGER  "ql-popover-trigger"
#define QL_KIT_POPOVER_CONTENT  "ql-popover-content"
#define QL_KIT_VLIST_CLASS      "ql-virtual-list"
#define QL_KIT_VLIST_ITEM       "ql-virtual-item"
#define QL_KIT_IVIEWER_CLASS    "ql-image-viewer"
#define QL_KIT_IVIEWER_IMAGE    "ql-iv-image"
#define QL_KIT_IVIEWER_PREV     "ql-iv-prev"
#define QL_KIT_IVIEWER_NEXT     "ql-iv-next"
#define QL_KIT_IVIEWER_CAPTION  "ql-iv-caption"
#define QL_KIT_FORM_WIDGET_CLASS "ql-form"
#define QL_KIT_TIMEPICKER_CLASS "ql-timepicker"
#define QL_KIT_TP_VALUE         "ql-time-value"
#define QL_KIT_TP_UP            "ql-time-up"
#define QL_KIT_TP_DOWN          "ql-time-down"
#define QL_KIT_CMD_CLASS        "ql-command-palette"
#define QL_KIT_CMD_INPUT        "ql-cmd-input"
#define QL_KIT_CMD_ITEM         "ql-cmd-item"

/* 表单校验规则：没有 model 层之前的实用子集 */
typedef enum {
    QL_KIT_RULE_REQUIRED = 0,
    QL_KIT_RULE_MIN_LEN,
    QL_KIT_RULE_MAX_LEN,
    QL_KIT_RULE_EQUALS,
} QLKitRuleKind;

typedef struct {
    const char *input_id;   /* <input>/<textarea> 的 id */
    const char *field_id;   /* FormField 的 id；NULL = 不写 error */
    int         kind;       /* QLKitRuleKind */
    int         arg;        /* MIN/MAX_LEN 的长度 */
    const char *equals;     /* EQUALS 的对比值 */
    const char *message;    /* 失败时写进 FormField.error */
} QLKitRule;

/*
 * 校验一组规则；全部通过发 submit，否则把第一条失败写进 FormField.error
 * 并发 invalid（data = int* 规则下标）。
 * 返回 QL_OK / QL_ERR_INVAL（有规则失败或参数非法）。
 */
QLErr ql_kit_form_validate(QLWidget *form, const QLKitRule *rules,
                           int count, int *first_bad);
extern const QLWidgetBehavior ql_kit_checkbox;
extern const QLWidgetBehavior ql_kit_radio;
extern const QLWidgetBehavior ql_kit_textarea;
extern const QLWidgetBehavior ql_kit_iconbutton;
extern const QLWidgetBehavior ql_kit_list;
extern const QLWidgetBehavior ql_kit_progress;
extern const QLWidgetBehavior ql_kit_tooltip;

#endif /* QLGL_KIT_H */
