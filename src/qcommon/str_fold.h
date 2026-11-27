#ifndef STR_FOLD_H
#define STR_FOLD_H

// Fold UTF-8 to printable ASCII for the ASCII-only retail fonts. Accented Latin
// letters lose their diacritics (Polish "Glosniki" stays "Glosniki" after the
// stroke on l is dropped, Vietnamese e with accents becomes e), typographic
// punctuation becomes ASCII, everything else becomes '?'. outSize includes the
// terminating NUL; the output is always NUL-terminated.
void Str_FoldToAscii(const char *utf8, char *out, int outSize);

#endif
