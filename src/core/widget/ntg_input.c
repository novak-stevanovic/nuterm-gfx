#include "ntg.h"
#include "shared/ntg_shared_internal.h"
#include <assert.h>

/* ========================================================================== */
/* -------------------------------------------------------------------------- */
/* STATIC */
/* -------------------------------------------------------------------------- */
/* ========================================================================== */


// static inline struct ntg_vcell
// determine_bg_vcell(const ntg_input* input)
// {
//     struct nt_gfx gfx = text_wgt->ro.opts.gfx;
//     enum ntg_text_bg_mode bg_mode = text_wgt->ro.opts.bg_mode;
// 
//     /* Ignore all styles except NT_STYLE_REVERSE */
//     if(bg_mode == NTG_TEXT_BG_FULL)
//         return ntg_vcell_new_full_bg(gfx.fg, gfx.bg, gfx.style & NT_STYLE_REVERSE);
//     else
//         return ntg_vcell_new_overlay_bg(gfx.fg, gfx.style & NT_STYLE_REVERSE);
// }

static inline struct nt_gfx
get_effective_gfx(const ntg_input* input)
{
    enum ntg_input_state state = ntg_input_get_state(input);

    switch(state)
    {
        case NTG_INPUT_DISABLED:
            return input->ro.gfx.disabled;
        case NTG_INPUT_ENABLED:
            return input->ro.gfx.enabled;
        case NTG_INPUT_FOCUSED:
            return input->ro.gfx.focused;
        case NTG_INPUT_ACTIVE:
            return input->ro.gfx.active;
    }

    return input->ro.gfx.disabled;
}

static inline struct nt_gfx
get_effective_gfx_cursor(const ntg_input* input)
{
    enum ntg_input_state state = ntg_input_get_state(input);

    switch(state)
    {
        case NTG_INPUT_DISABLED:
            return input->ro.gfx.disabled_cursor;
        case NTG_INPUT_ENABLED:
            return input->ro.gfx.enabled_cursor;
        case NTG_INPUT_FOCUSED:
            return input->ro.gfx.focused_cursor;
        case NTG_INPUT_ACTIVE:
            return input->ro.gfx.active_cursor;
    }

    return input->ro.gfx.disabled_cursor;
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

    ntg_widget_mark_dirty((ntg_widget*)input, NTG_WIDGET_DIRTY_DRAW);
}

static void activate(ntg_input* input)
{
    input->ro.active = true;

    update_text_gfx(input);

    struct ntg_input_vtable* vtable = ntg_in_vtbl(input);
    if(vtable->activate_fn)
        vtable->activate_fn(input);

    ntg_object_event_raise(ntg_obj(input), NTG_EVENT_INPUT_ACTIVATE, NULL);
}

static void deactivate(ntg_input* input)
{
    input->ro.active = false;

    update_text_gfx(input);

    struct ntg_input_vtable* vtable = ntg_in_vtbl(input);
    if(vtable->deactivate_fn)
        vtable->deactivate_fn(input);

    ntg_object_event_raise(ntg_obj(input), NTG_EVENT_INPUT_DEACTIVATE, NULL);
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
        .gfx.enabled = input->ro.gfx.enabled,
        .gfx.disabled = input->ro.gfx.disabled,
        .gfx.focused = input->ro.gfx.focused,
        .gfx.active = input->ro.gfx.active,
        .gfx.enabled_cursor = input->ro.gfx.enabled_cursor,
        .gfx.disabled_cursor = input->ro.gfx.disabled_cursor,
        .gfx.focused_cursor = input->ro.gfx.focused_cursor,
        .gfx.active_cursor = input->ro.gfx.active_cursor,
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

    if(nt_gfx_are_eql(opts_final.gfx.enabled, NT_GFX_ZERO) &&
        nt_gfx_are_eql(opts_final.gfx.disabled, NT_GFX_ZERO) &&
        nt_gfx_are_eql(opts_final.gfx.active, NT_GFX_ZERO) &&
        nt_gfx_are_eql(opts_final.gfx.focused, NT_GFX_ZERO) &&
        nt_gfx_are_eql(opts_final.gfx.enabled_cursor, NT_GFX_ZERO) &&
        nt_gfx_are_eql(opts_final.gfx.disabled_cursor, NT_GFX_ZERO) &&
        nt_gfx_are_eql(opts_final.gfx.active_cursor, NT_GFX_ZERO) &&
        nt_gfx_are_eql(opts_final.gfx.focused_cursor, NT_GFX_ZERO))
    {
        opts_final.gfx.focused = nt_gfx_invert_style(NT_GFX_ZERO);
        opts_final.gfx.focused_cursor = nt_gfx_invert_style(NT_GFX_ZERO);
        opts_final.gfx.active = nt_gfx_invert_style(NT_GFX_ZERO);
    }

    input->ro.gfx.enabled = opts_final.gfx.enabled;
    input->ro.gfx.disabled = opts_final.gfx.disabled;
    input->ro.gfx.focused = opts_final.gfx.focused;
    input->ro.gfx.active = opts_final.gfx.active;
    input->ro.gfx.enabled_cursor = opts_final.gfx.enabled_cursor;
    input->ro.gfx.disabled_cursor = opts_final.gfx.disabled_cursor;
    input->ro.gfx.focused_cursor = opts_final.gfx.focused_cursor;
    input->ro.gfx.active_cursor = opts_final.gfx.active_cursor;
    input->ro.activate_key = (nt_key_are_eql(opts_final.activate_key, NT_KEY_ZERO) ? 
            nt_key_utf32_new(13, false) :
            opts_final.activate_key);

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

    if(input->ro.active)
        deactivate(input);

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

enum ntg_input_state ntg_input_get_state(const ntg_input* input)
{
    if(input->ro.active)
        return NTG_INPUT_ACTIVE;
    else
    {
        return (ntg_widget_is_focused(ntg_wgt(input)) ?
                NTG_INPUT_FOCUSED :
                (input->ro.enabled ? NTG_INPUT_ENABLED : NTG_INPUT_DISABLED));
    }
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

    if(!vtable->active_fn)
        return NTG_ERR_BAD_VTABLE;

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
    },
    .active_fn = ntg_input_active_fn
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

bool ntg_input_process_key_fn(ntg_widget* _input, const struct ntg_widget_key* event)
{
    if(!_input || !event) return false;

    ntg_input* input = ntg_in(_input);
    enum ntg_input_state state = ntg_input_get_state(input);
    nt_key key = event->key;

    struct ntg_input_vtable* vtable = ntg_in_vtbl(input);

    switch(state)
    {
        case NTG_INPUT_DISABLED:
            assert(0);
        case NTG_INPUT_ENABLED:
            assert(0);
        case NTG_INPUT_FOCUSED:
            if(nt_key_are_eql(key, input->ro.activate_key)) /* activate */
            {
                activate(input);
                return true;
            }
            else
                return false;
        case NTG_INPUT_ACTIVE:
            if(vtable->active_fn)
                return vtable->active_fn(input, event->key);
            else
                return false;
        break;
    }

    return false;
}

/* Mouse will have to change cursor, for now this is all it does */
bool ntg_input_process_mouse_fn(ntg_widget* _input, const struct ntg_widget_mouse* event)
{
    if(!_input || !event) return false;

    ntg_input* input = ntg_in(_input);
    enum ntg_input_state state = ntg_input_get_state(input);
    nt_mouse mouse = event->mouse;
    bool click = (mouse.type == NT_MOUSE_CLICK_LEFT) || (mouse.type == NT_MOUSE_CLICK_RIGHT);

    if((state == NTG_INPUT_FOCUSED) && click)
    {
        activate(input);
        return true;
    }
    else
        return false;
}

void ntg_input_focus_fn(ntg_widget* _input)
{
    ntg_text_wgt_focus_fn(_input);

    update_text_gfx(ntg_in(_input));
}

void ntg_input_unfocus_fn(ntg_widget* _input)
{
    ntg_text_wgt_unfocus_fn(_input);

    ntg_input* input = ntg_in(_input);

    if(input->ro.active)
    {
        deactivate(input);
    }

    update_text_gfx(ntg_in(_input));
}

/* TODO: Cursor is currently drawn always at (0, 0). Floating/overlay mode is not respected. */
void ntg_input_post_draw_fn(
        const ntg_text_wgt* _input,
        ntg_widget_tmp_draw* out_drawing,
        sarena* arena)
{
    (void)_input;
    (void)out_drawing;
    (void)arena;

    ntg_input* input = ntg_in(_input);

    struct nt_gfx effective_gfx_cursor = get_effective_gfx_cursor(input);

    struct ntg_vcell old_cursor_cell = ntg_widget_tmp_draw_get(out_drawing, ntg_xy_new(0, 0));

    struct ntg_vcell cursor_cell = ntg_vcell_new_full(
            old_cursor_cell.data.full.cp,
            effective_gfx_cursor);

    ntg_widget_tmp_draw_set(out_drawing, cursor_cell, ntg_xy_new(0, 0));
}

bool ntg_input_active_fn(ntg_input* input, nt_key key)
{
    if(nt_key_utf32_match(key, 27))
    {
        deactivate(input);
        return true;
    }
    if(key.type == NT_KEY_UTF32)
    {
        struct ntg_str_view curr_text = ntg_text_wgt_get_text(ntg_txt(input));

        /* Printable character */
        if((key.data.utf32.cp >= 32) && (key.data.utf32.cp < 127))
        {
            uint8_t _utf8 = 0;
            size_t _len = 0;
            int status = uc_utf32_to_utf8_single(key.data.utf32.cp, 0, &_utf8, &_len);
            if(status) /* Error? */
                return false;

            ntg_text_wgt_insert_text(ntg_txt(input), (const char*)&_utf8, _len, curr_text.len);

            return true;
        }
        /* Newline */
        else if(key.data.utf32.cp == 13)
        {
            ntg_text_wgt_insert_text(ntg_txt(input), "\n", 1, curr_text.len);

            return true;
        }
        /* Backspace */
        else if(key.data.utf32.cp == 127)
        {
            if(curr_text.len >= 0)
            {
                ntg_text_wgt_rm_text(ntg_txt(input), curr_text.len - 1, 1);
            }
            return true;
        }
    }

    return false;
}
