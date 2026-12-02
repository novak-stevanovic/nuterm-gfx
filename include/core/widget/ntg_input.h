#ifndef NTG_INPUT_H
#define NTG_INPUT_H

#include "shared/ntg_shared.h"
#include "core/widget/ntg_text_wgt.h"

/* TODO ROADMAP:
1. Primitive text manipulation(no cursor: changing only at the end). viewport is always at edge.
2. Add cursor, cursor gfx, etc. rethink default invert gfx setting
3. Other opts: scrolloff
4. Mouse
*/

/* ========================================================================== */
/* -------------------------------------------------------------------------- */
/* PUBLIC */
/* -------------------------------------------------------------------------- */
/* ========================================================================== */

/* ========================================================================== */
/* TYPES */
/* ========================================================================== */

struct ntg_input_opts
{
    enum ntg_orient orient;

    /* Default: ENTER, ESC */
    nt_key activate_key, confirm_key; /* confirm key deactivates input */

    struct 
    {
        /* If are all set to NT_GFX_ZERO, default values are used:
        disabled = NT_GFX_ZERO,
        enabled = NT_GFX_ZERO,
        focused = nt_gfx_invert_style(NT_GFX_ZERO),
        active = nt_gfx_invert_style(NT_GFX_ZERO),

        disabled_cursor = NT_GFX_ZERO (invisible),
        enabled_cursor = NT_GFX_ZERO (invisible),
        focused_cursor = nt_gfx_invert_style(NT_GFX_ZERO) (invisible),
        active_cursor = NT_GFX_ZERO (visible) */

        /* If NTG_TEXT_BG_OVERLAY bg colors are ignored. */
        struct nt_gfx disabled, enabled, focused, active;

        struct nt_gfx disabled_cursor, enabled_cursor, focused_cursor, active_cursor;
    } gfx;

    enum ntg_text_wrap wrap;
    enum ntg_text_line_mode line_mode;
    enum ntg_align prim_align; // active only if NTG_TEXT_LINE_ALIGN
    enum ntg_align sec_align;
    enum ntg_text_bg_mode bg_mode;

    size_t indent;
};

static const struct ntg_input_opts NTG_INPUT_OPTS_ZERO = {0};

enum ntg_input_state
{
    NTG_INPUT_DISABLED,
    NTG_INPUT_ENABLED,
    NTG_INPUT_FOCUSED, /* Implies enabled */
    NTG_INPUT_ACTIVE /* Implies enabled & focused */
};

struct ntg_input
{
    /* PRIVATE INHERIT */
    ntg_text_wgt _base;

    struct
    {
        bool enabled, active; /* If disabled, active = false */

        nt_key activate_key;

        struct
        {
            struct nt_gfx disabled, enabled, focused, active;

            struct nt_gfx disabled_cursor, enabled_cursor, focused_cursor, active_cursor;
        } gfx;
    } ro;

    struct
    {
        bool (*active_fn)(ntg_input* input, nt_key key);
    } priv;
};

/* ========================================================================== */
/* FUNCTIONS */
/* ========================================================================== */

/* ------------------------------------------------------ */
/* INIT/DEINIT */
/* ------------------------------------------------------ */

NTG_API int
ntg_input_init(ntg_input* input, const struct ntg_input_opts* opts);

NTG_API int
ntg_input_deinit(ntg_input* input);

/* ------------------------------------------------------ */
/* OPTS */
/* ------------------------------------------------------ */

NTG_API int
ntg_input_get_opts(ntg_input* input, struct ntg_input_opts* out_opts);

NTG_API int
ntg_input_set_opts(ntg_input* input, const struct ntg_input_opts* opts);

/* ------------------------------------------------------ */
/* EVENT */
/* ------------------------------------------------------ */

NTG_API int
ntg_input_enable(ntg_input* input);

NTG_API int
ntg_input_disable(ntg_input* input);

NTG_API enum ntg_input_state
ntg_input_get_state(const ntg_input* input);

/* ------------------------------------------------------ */
/* TEXT */
/* ------------------------------------------------------ */

NTG_API struct ntg_str_view
ntg_input_get_text(const struct ntg_input* input);

NTG_API int
ntg_input_set_text(ntg_input* input, const char* text, size_t len);

NTG_API int
ntg_input_set_text_cstr(ntg_input* input, const char* text);

/* ========================================================================== */
/* -------------------------------------------------------------------------- */
/* PROTECTED */
/* -------------------------------------------------------------------------- */
/* ========================================================================== */

/* ========================================================================== */
/* TYPES */
/* ========================================================================== */

struct ntg_input_vtable
{
    struct ntg_text_wgt_vtable base;

    /* Keys are sent to this function while the input is in active state.
     * Can be used to create keybinds for text manipulation. */
    bool (*active_fn)(ntg_input* input, nt_key key); /* non-NULL */

    void (*enable_fn)(ntg_input* input);
    void (*disable_fn)(ntg_input* input);

    void (*activate_fn)(ntg_input* input);
    void (*deactivate_fn)(ntg_input* input);
};

/* ========================================================================== */
/* FUNCTIONS */
/* ========================================================================== */

NTG_API int
ntg_input_init_inherit(
        ntg_input* input,
        const struct ntg_input_vtable* vtable,
        const ntg_type* type,
        struct ntg_widget_layout_dt* layout_dt);

/* ------------------------------------------------------ */
/* IMPLEMENT */
/* ------------------------------------------------------ */

NTG_API extern const struct ntg_input_vtable NTG_INPUT_VTABLE;

NTG_API int
ntg_input_layout_prepare_fn(
        ntg_widget* widget, 
        struct ntg_widget_layout_dt* layout_dt,
        sarena* arena);

NTG_API int
ntg_input_measure_fn(
        const ntg_widget* _input,
        struct ntg_widget_layout_dt* layout_dt,
        enum ntg_orient orient,
        sarena* arena,
        uint32_t* relayout,
        struct ntg_widget_measure* out_measure);

NTG_API int
ntg_input_draw_fn(
        const ntg_widget* _input,
        struct ntg_widget_layout_dt* layout_dt,
        ntg_widget_tmp_draw* out_drawing,
        sarena* arena);

NTG_API void
ntg_input_deinit_fn(ntg_object* _input);

NTG_API bool
ntg_input_process_key_fn(ntg_widget* _input, const struct ntg_widget_key* event);

NTG_API bool
ntg_input_process_mouse_fn(ntg_widget* _input, const struct ntg_widget_mouse* event);

NTG_API void
ntg_input_focus_fn(ntg_widget* _input);

NTG_API void
ntg_input_unfocus_fn(ntg_widget* _input);

NTG_API void
ntg_input_post_draw_fn(
        const ntg_text_wgt* _input,
        ntg_widget_tmp_draw* out_drawing,
        sarena* arena);

/* Default implementation
 * ESC: exits active state
 * BACKSPACE: deletes last character
 * Other printable characters: are inserted at cursor position. */
NTG_API bool
ntg_input_active_fn(ntg_input* input, nt_key key);

#endif // NTG_INPUT_H
