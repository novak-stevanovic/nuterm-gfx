#include "ntg.h"
#include "shared/ntg_shared_internal.h"
#include <assert.h>

// TODO: code is mostly copied from ntg_button

/* ========================================================================== */
/* -------------------------------------------------------------------------- */
/* STATIC */
/* -------------------------------------------------------------------------- */
/* ========================================================================== */

static inline struct nt_gfx
get_effective_gfx(const ntg_input* input)
{
    return (ntg_widget_is_focused(ntg_wgt(input)) ?
            input->ro.focused_gfx :
            (input->ro.enabled ? input->ro.enabled_gfx : input->ro.disabled_gfx));
}

static void update_text_gfx(ntg_input* input)
{
    struct ntg_text_wgt_opts text_opts = {
        .orient = ntg_txt(input)->ro.opts.orient,
        .gfx = get_effective_gfx(input),
        .wrap = ntg_txt(input)->ro.opts.wrap,
        .line_mode = ntg_txt(input)->ro.opts.line_mode,
        .prim_align = ntg_txt(input)->ro.opts.prim_align,
        .sec_align = ntg_txt(input)->ro.opts.sec_align,
        .bg_mode = ntg_txt(input)->ro.opts.bg_mode,
        .indent = ntg_txt(input)->ro.opts.indent
    };

    ntg_text_wgt_set_opts(ntg_txt(input), &text_opts);
}

/* ========================================================================== */
/* -------------------------------------------------------------------------- */
/* PUBLIC */
/* -------------------------------------------------------------------------- */
/* ========================================================================== */

/* ========================================================================== */
/* TYPES */
/* ========================================================================== */

/* ========================================================================== */
/* FUNCTIONS */
/* ========================================================================== */

/* ------------------------------------------------------ */
/* INIT/DEINIT */
/* ------------------------------------------------------ */

int ntg_input_init(ntg_input* input, const struct ntg_input_opts* opts)
{
    if(!input)
        return NTG_ERR_INV_ARG;

    int status = ntg_input_init_inherit(input, &NTG_INPUT_VTABLE, &NTG_TYPE_INPUT, NULL);
    NTG_POST_INHERIT_CHECK(status);

    ntg_input_set_opts(input, opts);
    return 0;
}

int ntg_input_deinit(ntg_input* input)
{
    if(!input) return NTG_ERR_INV_ARG;

    ntg_object_zero(input);
    ntg_text_wgt_deinit(ntg_txt(input));

    return 0;
}

/* ------------------------------------------------------ */
/* OPTS */
/* ------------------------------------------------------ */

int ntg_input_get_opts(ntg_input* input, struct ntg_input_opts* out_opts)
{
    if(!input || !out_opts) return NTG_ERR_INV_ARG;

    (*out_opts) = (struct ntg_input_opts) {
        .orient = ntg_txt(input)->ro.opts.orient,
        .enabled_gfx = input->ro.enabled_gfx,
        .disabled_gfx = input->ro.disabled_gfx,
        .focused_gfx = input->ro.focused_gfx,
        .wrap = ntg_txt(input)->ro.opts.wrap,
        .line_mode = ntg_txt(input)->ro.opts.line_mode,
        .prim_align = ntg_txt(input)->ro.opts.prim_align,
        .sec_align = ntg_txt(input)->ro.opts.sec_align,
        .bg_mode = ntg_txt(input)->ro.opts.bg_mode,
        .indent = ntg_txt(input)->ro.opts.indent
    };

    return 0;
}

int ntg_input_set_opts(ntg_input* input, const struct ntg_input_opts* opts)
{
    if(!input) return NTG_ERR_INV_ARG;

    struct ntg_input_opts opts_final = (opts ? (*opts) : NTG_INPUT_OPTS_ZERO);

    if(nt_gfx_are_eql(opts_final.enabled_gfx, NT_GFX_ZERO) &&
        nt_gfx_are_eql(opts_final.disabled_gfx, NT_GFX_ZERO) &&
        nt_gfx_are_eql(opts_final.focused_gfx, NT_GFX_ZERO))
    {
        opts_final.focused_gfx = nt_gfx_invert_style(NT_GFX_ZERO);
    }

    input->ro.enabled_gfx = opts_final.enabled_gfx;
    input->ro.disabled_gfx = opts_final.disabled_gfx;
    input->ro.focused_gfx = opts_final.focused_gfx;

    struct ntg_text_wgt_opts text_opts = {
        .orient = opts_final.orient,
        .gfx = get_effective_gfx(input),
        .wrap = opts_final.wrap,
        .line_mode = opts_final.line_mode,
        .prim_align = opts_final.prim_align,
        .sec_align = opts_final.sec_align,
        .bg_mode = opts_final.bg_mode,
        .indent = opts_final.indent
    };
    
    ntg_text_wgt_set_opts(ntg_txt(input), &text_opts);

    return 0;
}

/* ------------------------------------------------------ */
/* CLICK HANDLER */
/* ------------------------------------------------------ */

int ntg_input_enable(ntg_input* input)
{
    if(!input) return NTG_ERR_INV_ARG;

    if(input->ro.enabled) return 0;

    ntg_widget_set_focusable(ntg_wgt(input), NTG_WIDGET_FCSABLE);
    ntg_widget_set_clickable(ntg_wgt(input), NTG_WIDGET_CLKABLE_CONT);

    input->ro.enabled = true;

    update_text_gfx(input);

    struct ntg_input_vtable* vtable = ntg_in_vtbl(input);
    if(vtable->enable_fn)
        vtable->enable_fn(input);

    ntg_object_event_raise(ntg_obj(input), NTG_EVENT_INPUT_ENABLE, NULL);

    return 0;
}

int ntg_input_disable(ntg_input* input)
{
    if(!input) return NTG_ERR_INV_ARG;

    if(!input->ro.enabled) return 0;

    ntg_widget_set_focusable(ntg_wgt(input), NTG_WIDGET_UNFCSABLE);
    ntg_widget_set_clickable(ntg_wgt(input), NTG_WIDGET_UNCLKABLE);

    input->ro.enabled = false;

    update_text_gfx(input);

    struct ntg_input_vtable* vtable = ntg_in_vtbl(input);
    if(vtable->disable_fn)
        vtable->disable_fn(input);

    ntg_object_event_raise(ntg_obj(input), NTG_EVENT_INPUT_DISABLE, NULL);

    return 0;
}

/* ------------------------------------------------------ */
/* TEXT */
/* ------------------------------------------------------ */

struct ntg_str_view ntg_input_get_text(const struct ntg_input* input)
{
    return ntg_text_wgt_get_text(ntg_txt(input));
}

int ntg_input_set_text(ntg_input* input, const char* text, size_t len)
{
    return ntg_text_wgt_set_text(ntg_txt(input), text, len);
}

int ntg_input_set_text_cstr(ntg_input* input, const char* text)
{
    if(!input)
        return NTG_ERR_INV_ARG;

    return ntg_text_wgt_set_text_cstr(ntg_txt(input), text);
}

/* ------------------------------------------------------ */
/* SCROLL */
/* ------------------------------------------------------ */

int ntg_input_set_scroll(ntg_input* input, ntg_xy scroll)
{
    if(!input) return NTG_ERR_INV_ARG;

    int status = ntg_text_wgt_set_scroll(ntg_txt(input), scroll);

    switch(status)
    {
        case 0:
            return 0;
        default:
            return NTG_ERR_UNEXPECTED;
    }
}

int ntg_input_scroll(ntg_input* input, ntg_dxy scroll_diff)
{
    if(!input) return NTG_ERR_INV_ARG;

    int status = ntg_text_wgt_scroll(ntg_txt(input), scroll_diff);

    switch(status)
    {
        case 0:
            return 0;
        default:
            return NTG_ERR_UNEXPECTED;
    }
}

/* ========================================================================== */
/* -------------------------------------------------------------------------- */
/* PROTECTED */
/* -------------------------------------------------------------------------- */
/* ========================================================================== */

/* ========================================================================== */
/* FUNCTIONS */
/* ========================================================================== */

int ntg_input_init_inherit(
        ntg_input* input,
        const struct ntg_input_vtable* vtable,
        const ntg_type* type,
        struct ntg_widget_layout_dt* layout_dt)
{
    if(!input || !type || !vtable)
        return NTG_ERR_INV_ARG;

    if(!ntg_type_instanceof(type, &NTG_TYPE_INPUT))
        return NTG_ERR_BAD_TYPE;

    int status = ntg_text_wgt_init_inherit(ntg_txt(input), &vtable->base, type, layout_dt);
    NTG_POST_INHERIT_CHECK_VTABLE(status);

    ntg_object_zero(input);

    ntg_input_enable(input);

    return 0;
}

/* ------------------------------------------------------ */
/* IMPLEMENT */
/* ------------------------------------------------------ */

const struct ntg_input_vtable NTG_INPUT_VTABLE = {
    .base = {
        .base = {
            .layout_prepare_fn = ntg_input_layout_prepare_fn,
            .measure_fn = ntg_input_measure_fn,
            .draw_fn = ntg_input_draw_fn,
            .base.deinit_fn = ntg_input_deinit_fn,
            .resize_cont_fn = ntg_text_wgt_cont_resize_fn,
            .handle_key_fn = ntg_input_process_key_fn,
            .handle_mouse_fn = ntg_input_process_mouse_fn,
            .focus_fn = ntg_input_focus_fn,
            .unfocus_fn = ntg_input_unfocus_fn
        },
        .post_draw_fn = ntg_input_post_draw_fn
    }
};

int ntg_input_layout_prepare_fn(
        ntg_widget* widget, 
        struct ntg_widget_layout_dt* layout_dt,
        sarena* arena)
{
    return ntg_text_wgt_layout_prepare_fn(widget, layout_dt, arena);
}

int ntg_input_measure_fn(
        const ntg_widget* _input,
        struct ntg_widget_layout_dt* layout_dt,
        enum ntg_orient orient,
        sarena* arena,
        uint32_t* relayout,
        struct ntg_widget_measure* out_measure)
{
    return ntg_text_wgt_measure_fn(
            _input, layout_dt, orient,
            arena, relayout, out_measure);
}

int ntg_input_draw_fn(
        const ntg_widget* _input,
        struct ntg_widget_layout_dt* layout_dt,
        ntg_widget_tmp_draw* out_drawing,
        sarena* arena)
{
    if(ntg_xy_is_zero_any(ntg_widget_get_size_cont(_input))) return 0;

    return ntg_text_wgt_draw_fn(_input, layout_dt, out_drawing, arena);
}

void ntg_input_deinit_fn(ntg_object* _input)
{
    ntg_input_deinit(ntg_in(_input));
}

// TODO
bool ntg_input_process_key_fn(ntg_widget* _input, const struct ntg_widget_key* event)
{
    assert(0);

    return false;
}

bool ntg_input_process_mouse_fn(ntg_widget* _input, const struct ntg_widget_mouse* event)
{
    if(!_input) return false;

    ntg_input* input = ntg_in(_input);
    
    assert(0);

    /*
    if(input->priv.click_fn && (event->mouse.type == NT_MOUSE_CLICK_LEFT))
        return input->priv.click_fn(input);
    else
        return false;
    */
}

void ntg_input_focus_fn(ntg_widget* _input)
{
    ntg_text_wgt_focus_fn(_input);

    update_text_gfx(ntg_in(_input));
}

void ntg_input_unfocus_fn(ntg_widget* _input)
{
    ntg_text_wgt_unfocus_fn(_input);

    update_text_gfx(ntg_in(_input));
}

void ntg_input_post_draw_fn(
        const ntg_text_wgt* _input,
        ntg_widget_tmp_draw* out_drawing,
        sarena* arena)
{
    (void)_input;
    (void)out_drawing;
    (void)arena;
}
