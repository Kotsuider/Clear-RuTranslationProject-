// Hyphen bitmap and advance correction. No changes to the font file.
static int g_HyphenWidthPercent = 100;
static LONG g_HyphenLogCount;
// -1 keeps font side bearings; otherwise total horizontal padding in pixels.
static int g_HyphenPadding = -1;
static BOOL HyphenCorrectionEnabled(void) {
    return g_HyphenWidthPercent != 100 || g_HyphenPadding >= 0;
}

static int HyphenWidth(int width) {
    if (width <= 0) return width;
    int scaled = MulDiv(width, g_HyphenWidthPercent, 100);
    return scaled > 0 ? scaled : 1;
}

static FIXED ScaleHyphenFixed(FIXED value) {
    LONG raw;
    memcpy(&raw, &value, sizeof(raw));
    raw = MulDiv(raw, g_HyphenWidthPercent, 100);
    memcpy(&value, &raw, sizeof(raw));
    return value;
}

static DWORD HyphenOutline(HDC dc, UINT format, LPGLYPHMETRICS gm,
    DWORD bytes, LPVOID buffer, const MAT2* matrix) {
    MAT2 narrow = *matrix;
    narrow.eM11 = ScaleHyphenFixed(narrow.eM11);
    narrow.eM21 = ScaleHyphenFixed(narrow.eM21);
    GLYPHMETRICS original;
    DWORD check = GetGlyphOutlineW(dc, L'-', GGO_METRICS, &original, 0, NULL, matrix);
    DWORD result = GetGlyphOutlineW(dc, L'-', format, gm, bytes, buffer, &narrow);
    if (result != GDI_ERROR && check != GDI_ERROR) {
        if (g_HyphenPadding >= 0) {
            gm->gmptGlyphOrigin.x = g_HyphenPadding / 2;
            gm->gmCellIncX = (short)(gm->gmBlackBoxX + g_HyphenPadding);
        } else {
            gm->gmCellIncX = (short)HyphenWidth(original.gmCellIncX);
        }
        if (InterlockedIncrement(&g_HyphenLogCount) <= 8) {
            DbgLog("[ClearHook] Hyphen: advance %d -> %d, bitmap %lu -> %lu, format=%u\n",
                original.gmCellIncX, gm->gmCellIncX,
                (unsigned long)original.gmBlackBoxX, (unsigned long)gm->gmBlackBoxX, format);
        }
    }
    return result;
}

static BOOL HyphenExtent(HDC dc, const WCHAR* text, int length,
    int maxExtent, LPINT fit, LPINT dx, LPSIZE size) {
    int advances[1024];
    if (!GetTextExtentExPointW(dc, text, length, 0, NULL, advances, size)) return FALSE;
    int targetAdvance = -1;
    if (g_HyphenPadding >= 0) {
        const MAT2 identity = {{0,1},{0,0},{0,0},{0,1}};
        GLYPHMETRICS gm;
        if (HyphenOutline(dc, GGO_METRICS, &gm, 0, NULL, &identity) != GDI_ERROR)
            targetAdvance = gm.gmCellIncX;
    }
    int removed = 0, previous = 0, fitted = 0;
    BOOL fits = TRUE;
    for (int i = 0; i < length; ++i) {
        int original = advances[i];
        if (text[i] == L'-') {
            int width = original - previous;
            removed += width - (targetAdvance >= 0 ? targetAdvance : HyphenWidth(width));
        }
        advances[i] -= removed;
        if (dx) dx[i] = advances[i];
        if (advances[i] > maxExtent) fits = FALSE;
        if (fits) fitted = i + 1;
        previous = original;
    }
    size->cx -= removed;
    if (fit) *fit = fitted;
    return TRUE;
}