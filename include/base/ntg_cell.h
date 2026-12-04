#ifndef NTG_CELL_H
#define NTG_CELL_H

#include <stdint.h>
#include "shared/ntg_shared.h"
#include "shared/ntg_error.h"
#include "thirdparty/genc.h"
#include "thirdparty/uconv.h"
#include "nt_gfx.h"

/* ========================================================================== */
/* -------------------------------------------------------------------------- */
/* PUBLIC */
/* -------------------------------------------------------------------------- */
/* ========================================================================== */

/* ========================================================================== */
/* TYPES */
/* ========================================================================== */

/* ------------------------------------------------------ */
/* CELL */
/* ------------------------------------------------------ */

enum ntg_cell_type
{
    NTG_CELL_FULL = 0,
    NTG_CELL_TRANSPARENT
};

struct ntg_cell
{
    enum ntg_cell_type type; 
    union
    {
        struct
        {
            uint32_t cp;
            struct nt_gfx gfx;
        } full;
        
        struct
        {
            int placeholder;
        } transparent;
    } data;
};

GENC_VECTOR_INLINE(ntg_cell_vec, struct ntg_cell, 1.5)

static const struct ntg_cell NTG_CELL_ZERO = {0};

static inline uint32_t
ntg_cell_cp_normalize(uint32_t cp)
{
    bool control = (cp < 0x20) || (cp >= 0x7F && cp <= 0x9F);

    bool surrogate = ((cp >= UC_UNICODE_SURROGATE_START) &&
                      (cp <= UC_UNICODE_SURROGATE_END));

    bool out_of_range = (cp > UC_UNICODE_MAX);

    if(control || surrogate || out_of_range)
        return ' ';
    else
        return cp;
}

static inline struct ntg_cell
ntg_cell_new_full(uint32_t cp, struct nt_gfx gfx)
{
    return (struct ntg_cell) {
        .type = NTG_CELL_FULL,
        .data.full = {
            .cp = cp,
            .gfx = gfx
        }
    };
}

static inline struct ntg_cell
ntg_cell_new_bg_gfx(struct nt_gfx gfx)
{
    return (struct ntg_cell) {
        .type = NTG_CELL_FULL,
        .data.full = {
             .cp = ' ',
             .gfx = gfx
        }
    };
}

static inline struct ntg_cell
ntg_cell_new_bg_color(nt_color bg)
{
    return (struct ntg_cell) {
        .type = NTG_CELL_FULL,
        .data.full = {
             .cp = ' ',
             .gfx = { .bg = bg }
        }
    };
}

static inline struct ntg_cell
ntg_cell_new_transparent(void)
{
    return (struct ntg_cell) {
        .type = NTG_CELL_TRANSPARENT,
        .data.transparent = {0}
    };
}

static inline struct ntg_cell
ntg_cell_normalize(struct ntg_cell cell)
{
    switch(cell.type)
    {
        case NTG_CELL_FULL:
            return ntg_cell_new_full(
                ntg_cell_cp_normalize(cell.data.full.cp),
                cell.data.full.gfx);

        case NTG_CELL_TRANSPARENT:
            return ntg_cell_new_transparent();

        default:
            return NTG_CELL_ZERO;
    }
}

static inline bool
ntg_cell_are_eql(struct ntg_cell cell1, struct ntg_cell cell2)
{
    if(cell1.type != cell2.type)
        return false;

    struct nt_gfx gfx1, gfx2;
    uint32_t cp1, cp2;

    switch(cell1.type)
    {
        case NTG_CELL_FULL:
            cp1 = ntg_cell_cp_normalize(cell1.data.full.cp);
            cp2 = ntg_cell_cp_normalize(cell2.data.full.cp);
            gfx1 = cell1.data.full.gfx;
            gfx2 = cell2.data.full.gfx;
            return (cp1 == cp2) && nt_gfx_are_eql(gfx1, gfx2);

        case NTG_CELL_TRANSPARENT:
            return true;

        default:
            return false;
    }
}

static inline struct ntg_cell
ntg_cell_overwrite(struct ntg_cell overwritten, struct ntg_cell overwriting)
{
    switch(overwriting.type)
    {
        case NTG_CELL_FULL:
            return overwriting; 
        case NTG_CELL_TRANSPARENT:
            return overwritten;
        default:
            return overwritten;
    }
}

#endif // NTG_CELL_H
