/*
 * HaLa Text Processing Module - C Implementation
 *
 * Comprehensive text NLP: tokenization, stemming, lemmatization, stopwords,
 * normalization, n-grams, TF-IDF, BM25, edit distance, Damerau-Levenshtein,
 * LCS, cosine/jaccard similarity, BLEU, ROUGE, sentiment analysis, keyword
 * extraction (TF-IDF + TextRank), extractive summarization, readability
 * scoring, vocabulary richness, language detection, hashing vectorizer,
 * word frequency, pad_sequence, and document similarity.
 *
 * Pure C11 -- math.h, stdlib.h, string.h, ctype.h, stdio.h only.
 */

#include "hala_memory.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdio.h>

#define malloc(size) hala_alloc(size)
#define calloc(count, size) hala_calloc((count), (size))
#define realloc(ptr, size) hala_realloc((ptr), (size))
#define free(ptr) hala_free(ptr)

#define HALA_TEXT_MAX_TOKENS    4096
#define HALA_TEXT_MAX_TOKEN_LEN 256
#define HALA_TEXT_MAX_VOCAB     8192
#define HALA_TEXT_MAX_DOCS      1024
#define HALA_TEXT_MAX_SENTENCES 512

/* ================================================================
 * Internal helpers
 * ================================================================ */

static void hala_text__tolower_str(char *dst, const char *src, int maxlen) {
    int i = 0;
    while (src[i] && i < maxlen - 1) {
        dst[i] = (char)tolower((unsigned char)src[i]);
        i++;
    }
    dst[i] = '\0';
}

static int hala_text__is_alnum(char c) {
    return isalnum((unsigned char)c) || c == '_';
}

static int hala_text__endswith(const char *w, const char *suffix) {
    int wl = (int)strlen(w), sl = (int)strlen(suffix);
    if (sl > wl) return 0;
    return strcmp(w + wl - sl, suffix) == 0;
}

static void hala_text__setsuffix(char *w, const char *suffix, const char *rep) {
    int wl = (int)strlen(w), sl = (int)strlen(suffix);
    w[wl - sl] = '\0';
    strcat(w, rep);
}

/* ================================================================
 * Tokenizer (word-boundary based)
 * ================================================================ */

int hala_text_tokenize(const char *text,
                       char tokens[][HALA_TEXT_MAX_TOKEN_LEN],
                       int max_tokens) {
    int count = 0, i = 0, len = (int)strlen(text);
    while (i < len && count < max_tokens) {
        while (i < len && !hala_text__is_alnum(text[i])) i++;
        if (i >= len) break;
        int start = i;
        while (i < len && hala_text__is_alnum(text[i])) i++;
        int tlen = i - start;
        if (tlen >= HALA_TEXT_MAX_TOKEN_LEN) tlen = HALA_TEXT_MAX_TOKEN_LEN - 1;
        memcpy(tokens[count], text + start, tlen);
        tokens[count][tlen] = '\0';
        count++;
    }
    return count;
}

int hala_text_tokenize_lower(const char *text,
                             char tokens[][HALA_TEXT_MAX_TOKEN_LEN],
                             int max_tokens) {
    int n = hala_text_tokenize(text, tokens, max_tokens);
    for (int i = 0; i < n; i++)
        for (int j = 0; tokens[i][j]; j++)
            tokens[i][j] = (char)tolower((unsigned char)tokens[i][j]);
    return n;
}

/* ================================================================
 * Sentence splitter
 * ================================================================ */

int hala_text_tokenize_sentences(const char *text,
                                 char sentences[][1024],
                                 int max_sentences) {
    int count = 0, i = 0, len = (int)strlen(text);
    while (i < len && count < max_sentences) {
        while (i < len && isspace((unsigned char)text[i])) i++;
        if (i >= len) break;
        int start = i;
        while (i < len) {
            if (text[i] == '.' || text[i] == '!' || text[i] == '?') { i++; break; }
            i++;
        }
        int slen = i - start;
        if (slen <= 0) continue;
        if (slen >= 1023) slen = 1023;
        memcpy(sentences[count], text + start, slen);
        sentences[count][slen] = '\0';
        while (slen > 0 && isspace((unsigned char)sentences[count][slen - 1]))
            sentences[count][--slen] = '\0';
        if (slen > 0) count++;
    }
    return count;
}

/* ================================================================
 * Character n-grams
 * ================================================================ */

int hala_text_char_ngrams(const char *text, int n,
                          char out[][HALA_TEXT_MAX_TOKEN_LEN], int max_out) {
    int len = (int)strlen(text), count = 0;
    for (int i = 0; i <= len - n && count < max_out; i++) {
        memcpy(out[count], text + i, n);
        out[count][n] = '\0';
        count++;
    }
    return count;
}

/* ================================================================
 * Stop words
 * ================================================================ */

static const char *HALA_STOP_WORDS[] = {
    "a","about","above","after","again","against","all","also","am","an",
    "and","any","are","aren","arent","as","at","be","because","been",
    "before","being","below","between","both","but","by","can","could",
    "couldn","couldnt","d","dare","did","didn","didnt","do","does",
    "doesn","doesnt","doing","don","dont","down","during","each","every",
    "few","for","from","further","had","hadn","hadnt","has","hasn","hasnt",
    "have","haven","havent","having","he","her","here","hers","herself",
    "him","himself","his","how","i","if","in","into","is","isn","isnt",
    "it","its","itself","just","ll","m","may","me","might","mine","more",
    "most","must","mustn","mustnt","my","myself","need","no","nor","not",
    "now","o","of","off","on","once","only","or","other","ought","our",
    "ours","ourselves","out","over","own","re","s","same","shall","shan",
    "shant","she","should","shouldn","shouldnt","so","some","such","t",
    "than","that","the","their","theirs","them","themselves","then",
    "there","these","they","this","those","through","to","too","under",
    "until","up","us","used","ve","very","was","wasn","wasnt","we",
    "were","weren","werent","what","when","where","which","while","who",
    "whom","whose","why","will","with","won","wont","would","wouldn",
    "wouldnt","y","you","your","yours","yourself","yourselves",
    NULL
};

static int hala_text__is_stopword(const char *word) {
    char lower[HALA_TEXT_MAX_TOKEN_LEN];
    hala_text__tolower_str(lower, word, HALA_TEXT_MAX_TOKEN_LEN);
    for (int i = 0; HALA_STOP_WORDS[i] != NULL; i++) {
        if (strcmp(lower, HALA_STOP_WORDS[i]) == 0) return 1;
    }
    return 0;
}

int hala_text_remove_stopwords(char tokens[][HALA_TEXT_MAX_TOKEN_LEN], int n,
                               char out[][HALA_TEXT_MAX_TOKEN_LEN]) {
    int count = 0;
    for (int i = 0; i < n; i++) {
        if (!hala_text__is_stopword(tokens[i]))
            strcpy(out[count++], tokens[i]);
    }
    return count;
}

/* ================================================================
 * Text cleaning
 * ================================================================ */

void hala_text_remove_punctuation(const char *text, char *out, int maxlen) {
    int j = 0;
    for (int i = 0; text[i] && j < maxlen - 1; i++)
        if (hala_text__is_alnum(text[i]) || isspace((unsigned char)text[i]))
            out[j++] = text[i];
    out[j] = '\0';
}

void hala_text_remove_numbers(const char *text, char *out, int maxlen) {
    int j = 0;
    for (int i = 0; text[i] && j < maxlen - 1; i++)
        if (!isdigit((unsigned char)text[i]))
            out[j++] = text[i];
    out[j] = '\0';
}

void hala_text_remove_html(const char *text, char *out, int maxlen) {
    int j = 0, in_tag = 0;
    for (int i = 0; text[i] && j < maxlen - 1; i++) {
        if (text[i] == '<') { in_tag = 1; continue; }
        if (text[i] == '>') { in_tag = 0; continue; }
        if (!in_tag) out[j++] = text[i];
    }
    out[j] = '\0';
}

void hala_text_remove_urls(const char *text, char *out, int maxlen) {
    int j = 0, i = 0, len = (int)strlen(text);
    while (i < len && j < maxlen - 1) {
        if ((i + 7 <= len && strncmp(text + i, "http://", 7) == 0) ||
            (i + 8 <= len && strncmp(text + i, "https://", 8) == 0) ||
            (i + 6 <= len && strncmp(text + i, "ftp://", 6) == 0) ||
            (i + 4 <= len && strncmp(text + i, "www.", 4) == 0)) {
            while (i < len && !isspace((unsigned char)text[i])) i++;
        } else {
            out[j++] = text[i++];
        }
    }
    out[j] = '\0';
}

/* ================================================================
 * Normalize: lowercase + collapse whitespace
 * ================================================================ */

void hala_text_normalize(const char *text, char *out, int maxlen) {
    int j = 0, prev_space = 1, i = 0;
    while (text[i] && isspace((unsigned char)text[i])) i++;
    for (; text[i] && j < maxlen - 1; i++) {
        if (isspace((unsigned char)text[i])) {
            if (!prev_space) { out[j++] = ' '; prev_space = 1; }
        } else {
            out[j++] = (char)tolower((unsigned char)text[i]);
            prev_space = 0;
        }
    }
    if (j > 0 && out[j - 1] == ' ') j--;
    out[j] = '\0';
}

/* ================================================================
 * Word-level N-grams
 * ================================================================ */

int hala_text_ngrams(char tokens[][HALA_TEXT_MAX_TOKEN_LEN], int n_tokens,
                     int n, char out[][1024], int max_out) {
    int count = 0;
    if (n < 1 || n > n_tokens) return 0;
    for (int i = 0; i <= n_tokens - n && count < max_out; i++) {
        out[count][0] = '\0';
        for (int k = 0; k < n; k++) {
            if (k > 0) strcat(out[count], " ");
            strcat(out[count], tokens[i + k]);
        }
        count++;
    }
    return count;
}

/* ================================================================
 * Porter Stemmer (full 5-step)
 * ================================================================ */

static int hala_text__is_vowel_at(const char *w, int i) {
    char c = w[i];
    if (c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u') return 1;
    if (c == 'y' && i > 0 && !(w[i-1]=='a'||w[i-1]=='e'||w[i-1]=='i'||w[i-1]=='o'||w[i-1]=='u'))
        return 1;
    return 0;
}

static int hala_text__measure(const char *stem) {
    int len = (int)strlen(stem), i = 0, m = 0;
    if (len == 0) return 0;
    while (i < len && !hala_text__is_vowel_at(stem, i)) i++;
    while (i < len) {
        while (i < len && hala_text__is_vowel_at(stem, i)) i++;
        if (i < len) {
            while (i < len && !hala_text__is_vowel_at(stem, i)) i++;
            m++;
        }
    }
    return m;
}

static int hala_text__has_vowel(const char *stem) {
    for (int i = 0; stem[i]; i++)
        if (hala_text__is_vowel_at(stem, i)) return 1;
    return 0;
}

static int hala_text__ends_double_consonant(const char *w) {
    int len = (int)strlen(w);
    if (len < 2) return 0;
    return (w[len-1] == w[len-2]) && !hala_text__is_vowel_at(w, len-1);
}

static int hala_text__cvc(const char *w) {
    int len = (int)strlen(w);
    if (len < 3) return 0;
    char c3 = w[len-1];
    int last_cons = !hala_text__is_vowel_at(w, len-1) && c3 != 'w' && c3 != 'x' && c3 != 'y';
    int mid_vowel = hala_text__is_vowel_at(w, len-2);
    int first_cons = !hala_text__is_vowel_at(w, len-3);
    return first_cons && mid_vowel && last_cons;
}

void hala_text_porter_stem(const char *word, char *out, int maxlen) {
    char w[HALA_TEXT_MAX_TOKEN_LEN];
    hala_text__tolower_str(w, word, HALA_TEXT_MAX_TOKEN_LEN);
    int len = (int)strlen(w);
    if (len <= 2) { strncpy(out, w, maxlen); out[maxlen-1]='\0'; return; }

    /* Step 1a */
    if (hala_text__endswith(w, "sses")) w[len-2] = '\0';
    else if (hala_text__endswith(w, "ies")) w[len-2] = '\0';
    else if (hala_text__endswith(w, "ss")) { /* keep */ }
    else if (w[len-1] == 's') w[len-1] = '\0';

    /* Step 1b */
    len = (int)strlen(w);
    int step1b_extra = 0;
    if (hala_text__endswith(w, "eed")) {
        char base[HALA_TEXT_MAX_TOKEN_LEN];
        strncpy(base, w, len - 3); base[len-3] = '\0';
        if (hala_text__measure(base) > 0) w[len-1] = '\0';
    } else if (hala_text__endswith(w, "ed")) {
        char base[HALA_TEXT_MAX_TOKEN_LEN];
        strncpy(base, w, len - 2); base[len-2] = '\0';
        if (hala_text__has_vowel(base)) { w[len-2] = '\0'; step1b_extra = 1; }
    } else if (hala_text__endswith(w, "ing")) {
        char base[HALA_TEXT_MAX_TOKEN_LEN];
        strncpy(base, w, len - 3); base[len-3] = '\0';
        if (hala_text__has_vowel(base)) { w[len-3] = '\0'; step1b_extra = 1; }
    }
    if (step1b_extra) {
        len = (int)strlen(w);
        if (hala_text__endswith(w, "at") || hala_text__endswith(w, "bl") ||
            hala_text__endswith(w, "iz")) {
            strcat(w, "e");
        } else if (hala_text__ends_double_consonant(w) &&
                   w[len-1] != 'l' && w[len-1] != 's' && w[len-1] != 'z') {
            w[len-1] = '\0';
        } else if (hala_text__measure(w) == 1 && hala_text__cvc(w)) {
            strcat(w, "e");
        }
    }

    /* Step 1c */
    len = (int)strlen(w);
    if (w[len-1] == 'y') {
        char base[HALA_TEXT_MAX_TOKEN_LEN];
        strncpy(base, w, len - 1); base[len-1] = '\0';
        if (hala_text__has_vowel(base)) w[len-1] = 'i';
    }

    /* Step 2 */
    typedef struct { const char *s; const char *r; } SR;
    SR step2[] = {
        {"ational","ate"},{"tional","tion"},{"enci","ence"},{"anci","ance"},
        {"izer","ize"},{"abli","able"},{"alli","al"},{"entli","ent"},
        {"eli","e"},{"ousli","ous"},{"ization","ize"},{"ation","ate"},
        {"ator","ate"},{"alism","al"},{"iveness","ive"},{"fulness","ful"},
        {"ousness","ous"},{"aliti","al"},{"iviti","ive"},{"biliti","ble"},
        {NULL,NULL}
    };
    for (int i = 0; step2[i].s; i++) {
        if (hala_text__endswith(w, step2[i].s)) {
            int sl = (int)strlen(step2[i].s);
            char base[HALA_TEXT_MAX_TOKEN_LEN];
            int wl2 = (int)strlen(w);
            strncpy(base, w, wl2 - sl); base[wl2 - sl] = '\0';
            if (hala_text__measure(base) > 0)
                hala_text__setsuffix(w, step2[i].s, step2[i].r);
            break;
        }
    }

    /* Step 3 */
    SR step3[] = {
        {"icate","ic"},{"ative",""},{"alize","al"},
        {"iciti","ic"},{"ical","ic"},{"ful",""},{"ness",""},
        {NULL,NULL}
    };
    for (int i = 0; step3[i].s; i++) {
        if (hala_text__endswith(w, step3[i].s)) {
            int sl = (int)strlen(step3[i].s);
            char base[HALA_TEXT_MAX_TOKEN_LEN];
            int wl2 = (int)strlen(w);
            strncpy(base, w, wl2 - sl); base[wl2 - sl] = '\0';
            if (hala_text__measure(base) > 0)
                hala_text__setsuffix(w, step3[i].s, step3[i].r);
            break;
        }
    }

    /* Step 4 */
    const char *step4[] = {
        "al","ance","ence","er","ic","able","ible","ant",
        "ement","ment","ent","ion","ou","ism","ate","iti",
        "ous","ive","ize", NULL
    };
    for (int i = 0; step4[i]; i++) {
        if (hala_text__endswith(w, step4[i])) {
            int sl = (int)strlen(step4[i]);
            char base[HALA_TEXT_MAX_TOKEN_LEN];
            int wl2 = (int)strlen(w);
            strncpy(base, w, wl2 - sl); base[wl2 - sl] = '\0';
            if (hala_text__measure(base) > 1) {
                if (strcmp(step4[i], "ion") == 0) {
                    int bl = (int)strlen(base);
                    if (bl > 0 && (base[bl-1] == 's' || base[bl-1] == 't'))
                        strcpy(w, base);
                } else {
                    strcpy(w, base);
                }
            }
            break;
        }
    }

    /* Step 5a */
    len = (int)strlen(w);
    if (w[len-1] == 'e') {
        char base[HALA_TEXT_MAX_TOKEN_LEN];
        strncpy(base, w, len - 1); base[len-1] = '\0';
        int m = hala_text__measure(base);
        if (m > 1) w[len-1] = '\0';
        else if (m == 1 && !hala_text__cvc(base)) w[len-1] = '\0';
    }

    /* Step 5b */
    len = (int)strlen(w);
    if (hala_text__measure(w) > 1 && hala_text__ends_double_consonant(w) && w[len-1] == 'l')
        w[len-1] = '\0';

    strncpy(out, w, maxlen);
    out[maxlen - 1] = '\0';
}

/* ================================================================
 * Lemmatizer (rule-based with irregular forms)
 * ================================================================ */

void hala_text_lemmatize(const char *word, char *out, int maxlen) {
    char w[HALA_TEXT_MAX_TOKEN_LEN];
    hala_text__tolower_str(w, word, HALA_TEXT_MAX_TOKEN_LEN);
    int len = (int)strlen(w);
    if (len <= 2) { strncpy(out, w, maxlen); out[maxlen-1]='\0'; return; }

    typedef struct { const char *form; const char *lemma; } Irreg;
    static const Irreg irregs[] = {
        {"are","be"},{"is","be"},{"was","be"},{"were","be"},{"been","be"},
        {"am","be"},{"being","be"},{"has","have"},{"had","have"},{"having","have"},
        {"does","do"},{"did","do"},{"doing","do"},{"goes","go"},{"went","go"},
        {"gone","go"},{"going","go"},{"ran","run"},{"running","run"},
        {"better","good"},{"best","good"},{"worse","bad"},{"worst","bad"},
        {"mice","mouse"},{"men","man"},{"women","woman"},{"children","child"},
        {"feet","foot"},{"teeth","tooth"},{"geese","goose"},{"oxen","ox"},
        {"leaves","leaf"},{"lives","life"},{"knives","knife"},{"wolves","wolf"},
        {"halves","half"},{"selves","self"},{"shelves","shelf"},
        {NULL,NULL}
    };
    for (int i = 0; irregs[i].form; i++) {
        if (strcmp(w, irregs[i].form) == 0) {
            strncpy(out, irregs[i].lemma, maxlen); out[maxlen-1]='\0'; return;
        }
    }

    /* Plural nouns */
    if (len > 4 && hala_text__endswith(w, "ies")) {
        strncpy(out, w, len - 3); out[len-3] = '\0'; strcat(out, "y"); return;
    }
    if (len > 4 && hala_text__endswith(w, "ves")) {
        strncpy(out, w, len - 3); out[len-3] = '\0'; strcat(out, "f"); return;
    }
    if (hala_text__endswith(w, "ses") || hala_text__endswith(w, "xes") ||
        hala_text__endswith(w, "zes")) {
        strncpy(out, w, len - 2); out[len-2] = '\0'; return;
    }
    if (hala_text__endswith(w, "ches") || hala_text__endswith(w, "shes")) {
        strncpy(out, w, len - 2); out[len-2] = '\0'; return;
    }
    if (w[len-1] == 's' && w[len-2] != 's' && len > 3) {
        strncpy(out, w, len - 1); out[len-1] = '\0'; return;
    }

    /* Past tense / gerund */
    if (len > 4 && hala_text__endswith(w, "ied")) {
        strncpy(out, w, len - 3); out[len-3] = '\0'; strcat(out, "y"); return;
    }
    if (len > 4 && hala_text__endswith(w, "ed")) {
        char cand[HALA_TEXT_MAX_TOKEN_LEN];
        strncpy(cand, w, len - 2); cand[len-2] = '\0';
        int cl = (int)strlen(cand);
        if (hala_text__endswith(cand, "at") || hala_text__endswith(cand, "iz") ||
            hala_text__endswith(cand, "bl")) {
            strcat(cand, "e");
            strncpy(out, cand, maxlen); out[maxlen-1]='\0'; return;
        }
        if (cl >= 2 && cand[cl-1] == cand[cl-2] &&
            cand[cl-1] != 'l' && cand[cl-1] != 's' && cand[cl-1] != 'z') {
            cand[cl-1] = '\0';
        }
        strncpy(out, cand, maxlen); out[maxlen-1]='\0'; return;
    }
    if (len > 5 && hala_text__endswith(w, "ing")) {
        char cand[HALA_TEXT_MAX_TOKEN_LEN];
        strncpy(cand, w, len - 3); cand[len-3] = '\0';
        int cl = (int)strlen(cand);
        if (cl >= 2 && cand[cl-1] == cand[cl-2] &&
            cand[cl-1] != 'l' && cand[cl-1] != 's' && cand[cl-1] != 'z') {
            cand[cl-1] = '\0';
        } else if (hala_text__cvc(cand)) {
            strcat(cand, "e");
        }
        strncpy(out, cand, maxlen); out[maxlen-1]='\0'; return;
    }

    strncpy(out, w, maxlen); out[maxlen - 1] = '\0';
}

/* ================================================================
 * Word frequency / vocabulary building
 * ================================================================ */

typedef struct {
    char word[HALA_TEXT_MAX_TOKEN_LEN];
    int count;
} HalaWordFreq;

int hala_text_word_freq(char tokens[][HALA_TEXT_MAX_TOKEN_LEN], int n,
                        HalaWordFreq *freq, int max_vocab) {
    int vsize = 0;
    for (int i = 0; i < n; i++) {
        int found = -1;
        for (int j = 0; j < vsize; j++) {
            if (strcmp(freq[j].word, tokens[i]) == 0) { found = j; break; }
        }
        if (found >= 0) {
            freq[found].count++;
        } else if (vsize < max_vocab) {
            strcpy(freq[vsize].word, tokens[i]);
            freq[vsize].count = 1;
            vsize++;
        }
    }
    return vsize;
}

/* ================================================================
 * TF-IDF
 * ================================================================ */

double hala_text_tf(const char *term,
                    char tokens[][HALA_TEXT_MAX_TOKEN_LEN], int n) {
    int count = 0;
    for (int i = 0; i < n; i++)
        if (strcmp(tokens[i], term) == 0) count++;
    return (n > 0) ? (double)count / n : 0.0;
}

double hala_text_idf(const char *term,
                     char docs[][HALA_TEXT_MAX_TOKENS][HALA_TEXT_MAX_TOKEN_LEN],
                     int *doc_lens, int n_docs) {
    int df = 0;
    for (int d = 0; d < n_docs; d++) {
        for (int i = 0; i < doc_lens[d]; i++) {
            if (strcmp(docs[d][i], term) == 0) { df++; break; }
        }
    }
    return log((double)(n_docs + 1) / (df + 1)) + 1.0;
}

double hala_text_tfidf(const char *term,
                       char tokens[][HALA_TEXT_MAX_TOKEN_LEN], int n,
                       char docs[][HALA_TEXT_MAX_TOKENS][HALA_TEXT_MAX_TOKEN_LEN],
                       int *doc_lens, int n_docs) {
    return hala_text_tf(term, tokens, n) *
           hala_text_idf(term, docs, doc_lens, n_docs);
}

/* ================================================================
 * BM25
 * ================================================================ */

double hala_text_bm25(const char *term,
                      char tokens[][HALA_TEXT_MAX_TOKEN_LEN], int n,
                      double avgdl, int n_docs, int df,
                      double k1, double b) {
    int tf_count = 0;
    for (int i = 0; i < n; i++)
        if (strcmp(tokens[i], term) == 0) tf_count++;
    double tf_val = (double)tf_count;
    double idf_val = log((n_docs - df + 0.5) / (df + 0.5) + 1.0);
    double denom = tf_val + k1 * (1.0 - b + b * (double)n / avgdl);
    return idf_val * (tf_val * (k1 + 1.0)) / denom;
}

/* ================================================================
 * Levenshtein edit distance
 * ================================================================ */

int hala_text_edit_distance(const char *a, const char *b) {
    int la = (int)strlen(a), lb = (int)strlen(b);
    int *prev = (int *)malloc((lb + 1) * sizeof(int));
    int *curr = (int *)malloc((lb + 1) * sizeof(int));
    if (!prev || !curr) { free(prev); free(curr); return -1; }
    for (int j = 0; j <= lb; j++) prev[j] = j;
    for (int i = 1; i <= la; i++) {
        curr[0] = i;
        for (int j = 1; j <= lb; j++) {
            int cost = (a[i-1] == b[j-1]) ? 0 : 1;
            int del = prev[j] + 1;
            int ins = curr[j-1] + 1;
            int sub = prev[j-1] + cost;
            curr[j] = del < ins ? (del < sub ? del : sub) : (ins < sub ? ins : sub);
        }
        int *tmp = prev; prev = curr; curr = tmp;
    }
    int result = prev[lb];
    free(prev); free(curr);
    return result;
}

/* ================================================================
 * Damerau-Levenshtein distance
 * ================================================================ */

int hala_text_damerau_levenshtein(const char *a, const char *b) {
    int la = (int)strlen(a), lb = (int)strlen(b);
    int rows = la + 1, cols = lb + 1;
    int *d = (int *)calloc(rows * cols, sizeof(int));
    if (!d) return -1;
    #define DL(i,j) d[(i)*cols+(j)]
    for (int i = 0; i <= la; i++) DL(i,0) = i;
    for (int j = 0; j <= lb; j++) DL(0,j) = j;
    for (int i = 1; i <= la; i++) {
        for (int j = 1; j <= lb; j++) {
            int cost = (a[i-1] == b[j-1]) ? 0 : 1;
            int del = DL(i-1,j) + 1;
            int ins = DL(i,j-1) + 1;
            int sub = DL(i-1,j-1) + cost;
            int best = del < ins ? (del < sub ? del : sub) : (ins < sub ? ins : sub);
            if (i > 1 && j > 1 && a[i-1] == b[j-2] && a[i-2] == b[j-1]) {
                int trans = DL(i-2,j-2) + cost;
                if (trans < best) best = trans;
            }
            DL(i,j) = best;
        }
    }
    int result = DL(la,lb);
    free(d);
    #undef DL
    return result;
}

/* ================================================================
 * Longest Common Subsequence
 * ================================================================ */

int hala_text_lcs_length(const char *a, const char *b) {
    int la = (int)strlen(a), lb = (int)strlen(b);
    int *prev = (int *)calloc(lb + 1, sizeof(int));
    int *curr = (int *)calloc(lb + 1, sizeof(int));
    if (!prev || !curr) { free(prev); free(curr); return -1; }
    for (int i = 1; i <= la; i++) {
        for (int j = 1; j <= lb; j++) {
            if (a[i-1] == b[j-1])
                curr[j] = prev[j-1] + 1;
            else
                curr[j] = prev[j] > curr[j-1] ? prev[j] : curr[j-1];
        }
        int *tmp = prev; prev = curr; curr = tmp;
        memset(curr, 0, (lb + 1) * sizeof(int));
    }
    int result = prev[lb];
    free(prev); free(curr);
    return result;
}

/* ================================================================
 * Cosine similarity (token-based)
 * ================================================================ */

double hala_text_cosine_similarity(
    char a[][HALA_TEXT_MAX_TOKEN_LEN], int na,
    char b[][HALA_TEXT_MAX_TOKEN_LEN], int nb) {
    /* Build combined vocabulary */
    char vocab[HALA_TEXT_MAX_VOCAB][HALA_TEXT_MAX_TOKEN_LEN];
    int vsize = 0;
    for (int i = 0; i < na && vsize < HALA_TEXT_MAX_VOCAB; i++) {
        int found = 0;
        for (int v = 0; v < vsize; v++)
            if (strcmp(vocab[v], a[i]) == 0) { found = 1; break; }
        if (!found) strcpy(vocab[vsize++], a[i]);
    }
    for (int i = 0; i < nb && vsize < HALA_TEXT_MAX_VOCAB; i++) {
        int found = 0;
        for (int v = 0; v < vsize; v++)
            if (strcmp(vocab[v], b[i]) == 0) { found = 1; break; }
        if (!found) strcpy(vocab[vsize++], b[i]);
    }
    /* Count vectors */
    double dot = 0, mag_a = 0, mag_b = 0;
    for (int v = 0; v < vsize; v++) {
        int ca = 0, cb = 0;
        for (int i = 0; i < na; i++) if (strcmp(a[i], vocab[v]) == 0) ca++;
        for (int i = 0; i < nb; i++) if (strcmp(b[i], vocab[v]) == 0) cb++;
        dot += ca * cb;
        mag_a += ca * ca;
        mag_b += cb * cb;
    }
    double denom = sqrt(mag_a) * sqrt(mag_b);
    return (denom > 0) ? dot / denom : 0.0;
}

/* ================================================================
 * Jaccard similarity (token-based)
 * ================================================================ */

double hala_text_jaccard_similarity(
    char a[][HALA_TEXT_MAX_TOKEN_LEN], int na,
    char b[][HALA_TEXT_MAX_TOKEN_LEN], int nb) {
    /* Count unique in union and intersection */
    char uni[HALA_TEXT_MAX_VOCAB][HALA_TEXT_MAX_TOKEN_LEN];
    int usize = 0;
    int inter = 0;
    for (int i = 0; i < na && usize < HALA_TEXT_MAX_VOCAB; i++) {
        int found = 0;
        for (int u = 0; u < usize; u++)
            if (strcmp(uni[u], a[i]) == 0) { found = 1; break; }
        if (!found) strcpy(uni[usize++], a[i]);
    }
    for (int i = 0; i < nb; i++) {
        int in_a = 0, in_u = 0;
        for (int u = 0; u < usize; u++)
            if (strcmp(uni[u], b[i]) == 0) { in_u = 1; break; }
        for (int j = 0; j < na; j++)
            if (strcmp(a[j], b[i]) == 0) { in_a = 1; break; }
        if (!in_u && usize < HALA_TEXT_MAX_VOCAB) strcpy(uni[usize++], b[i]);
        if (in_a) {
            /* Check not already counted */
            int already = 0;
            for (int k = 0; k < i; k++)
                if (strcmp(b[k], b[i]) == 0) { already = 1; break; }
            if (!already) inter++;
        }
    }
    return (usize > 0) ? (double)inter / usize : 0.0;
}

/* ================================================================
 * BLEU score (up to 4-gram, single reference)
 * ================================================================ */

static int hala_text__count_ngram_match(
    char cand[][HALA_TEXT_MAX_TOKEN_LEN], int nc,
    char ref[][HALA_TEXT_MAX_TOKEN_LEN], int nr, int n) {
    int matches = 0;
    int *used = (int *)calloc(nr, sizeof(int));
    if (!used) return 0;
    for (int i = 0; i <= nc - n; i++) {
        for (int j = 0; j <= nr - n; j++) {
            if (used[j]) continue;
            int match = 1;
            for (int k = 0; k < n; k++) {
                if (strcmp(cand[i+k], ref[j+k]) != 0) { match = 0; break; }
            }
            if (match) { matches++; used[j] = 1; break; }
        }
    }
    free(used);
    return matches;
}

double hala_text_bleu(char cand[][HALA_TEXT_MAX_TOKEN_LEN], int nc,
                      char ref[][HALA_TEXT_MAX_TOKEN_LEN], int nr,
                      int max_n) {
    if (nc == 0 || nr == 0) return 0.0;
    if (max_n > 4) max_n = 4;
    double log_bleu = 0.0;
    int valid = 0;
    for (int n = 1; n <= max_n; n++) {
        int total = nc - n + 1;
        if (total <= 0) break;
        int matches = hala_text__count_ngram_match(cand, nc, ref, nr, n);
        if (matches == 0) return 0.0;
        log_bleu += log((double)matches / total);
        valid++;
    }
    if (valid == 0) return 0.0;
    log_bleu /= valid;
    /* Brevity penalty */
    double bp = 1.0;
    if (nc < nr) bp = exp(1.0 - (double)nr / nc);
    return bp * exp(log_bleu);
}

/* ================================================================
 * ROUGE-N (recall-based)
 * ================================================================ */

double hala_text_rouge_n(char cand[][HALA_TEXT_MAX_TOKEN_LEN], int nc,
                         char ref[][HALA_TEXT_MAX_TOKEN_LEN], int nr,
                         int n) {
    if (nr == 0 || nc == 0 || n < 1) return 0.0;
    int ref_ngrams = nr - n + 1;
    if (ref_ngrams <= 0) return 0.0;
    int matches = hala_text__count_ngram_match(cand, nc, ref, nr, n);
    return (double)matches / ref_ngrams;
}

/* ================================================================
 * ROUGE-L (LCS-based F1)
 * ================================================================ */

double hala_text_rouge_l(char cand[][HALA_TEXT_MAX_TOKEN_LEN], int nc,
                         char ref[][HALA_TEXT_MAX_TOKEN_LEN], int nr) {
    if (nc == 0 || nr == 0) return 0.0;
    /* LCS on token sequences */
    int *prev = (int *)calloc(nr + 1, sizeof(int));
    int *curr = (int *)calloc(nr + 1, sizeof(int));
    if (!prev || !curr) { free(prev); free(curr); return 0.0; }
    for (int i = 1; i <= nc; i++) {
        for (int j = 1; j <= nr; j++) {
            if (strcmp(cand[i-1], ref[j-1]) == 0)
                curr[j] = prev[j-1] + 1;
            else
                curr[j] = prev[j] > curr[j-1] ? prev[j] : curr[j-1];
        }
        int *tmp = prev; prev = curr; curr = tmp;
        memset(curr, 0, (nr + 1) * sizeof(int));
    }
    int lcs = prev[nr];
    free(prev); free(curr);
    double prec = (double)lcs / nc;
    double rec = (double)lcs / nr;
    if (prec + rec == 0) return 0.0;
    return 2.0 * prec * rec / (prec + rec);
}

/* ================================================================
 * Sentiment analysis (lexicon-based)
 * ================================================================ */

static const struct { const char *word; double score; } HALA_SENTIMENT[] = {
    {"good",0.7},{"great",0.9},{"excellent",1.0},{"amazing",1.0},
    {"wonderful",0.9},{"fantastic",0.95},{"awesome",0.9},{"love",0.8},
    {"like",0.4},{"happy",0.8},{"joy",0.9},{"beautiful",0.8},
    {"perfect",1.0},{"best",0.9},{"nice",0.6},{"fine",0.3},
    {"positive",0.6},{"brilliant",0.9},{"superb",0.95},{"outstanding",0.9},
    {"pleasant",0.6},{"enjoy",0.7},{"delightful",0.8},{"impressive",0.8},
    {"bad",-0.7},{"terrible",-1.0},{"horrible",-1.0},{"awful",-0.9},
    {"worst",-1.0},{"hate",-0.9},{"dislike",-0.6},{"ugly",-0.7},
    {"poor",-0.6},{"sad",-0.7},{"angry",-0.8},{"disgusting",-0.9},
    {"disappointing",-0.7},{"negative",-0.6},{"boring",-0.5},
    {"dreadful",-0.9},{"unpleasant",-0.6},{"annoying",-0.6},
    {"frustrating",-0.7},{"mediocre",-0.3},{"painful",-0.7},
    {"not",-0.0},{"no",-0.0},{"never",-0.0},{"neither",-0.0},
    {NULL,0.0}
};

double hala_text_sentiment(char tokens[][HALA_TEXT_MAX_TOKEN_LEN], int n) {
    double score = 0.0;
    int hits = 0;
    double negation = 1.0;
    for (int i = 0; i < n; i++) {
        char lower[HALA_TEXT_MAX_TOKEN_LEN];
        hala_text__tolower_str(lower, tokens[i], HALA_TEXT_MAX_TOKEN_LEN);
        /* Check negation words */
        if (strcmp(lower, "not") == 0 || strcmp(lower, "no") == 0 ||
            strcmp(lower, "never") == 0 || strcmp(lower, "neither") == 0 ||
            strcmp(lower, "nor") == 0 || hala_text__endswith(lower, "nt")) {
            negation = -1.0;
            continue;
        }
        for (int j = 0; HALA_SENTIMENT[j].word; j++) {
            if (HALA_SENTIMENT[j].score != 0.0 &&
                strcmp(lower, HALA_SENTIMENT[j].word) == 0) {
                score += negation * HALA_SENTIMENT[j].score;
                hits++;
                break;
            }
        }
        negation = 1.0; /* reset after one word */
    }
    return (hits > 0) ? score / hits : 0.0;
}

/* ================================================================
 * Keyword extraction (TF-IDF based, single document)
 * ================================================================ */

typedef struct {
    char word[HALA_TEXT_MAX_TOKEN_LEN];
    double score;
} HalaKeyword;

static int hala_kw_cmp(const void *a, const void *b) {
    double sa = ((const HalaKeyword *)a)->score;
    double sb = ((const HalaKeyword *)b)->score;
    return (sb > sa) ? 1 : (sb < sa) ? -1 : 0;
}

int hala_text_extract_keywords_tfidf(
    char tokens[][HALA_TEXT_MAX_TOKEN_LEN], int n,
    HalaKeyword *out, int max_keywords) {
    /* Build vocab with TF scores, use simple IDF approximation */
    HalaWordFreq freq[HALA_TEXT_MAX_VOCAB];
    int vsize = hala_text_word_freq(tokens, n, freq, HALA_TEXT_MAX_VOCAB);
    HalaKeyword kws[HALA_TEXT_MAX_VOCAB];
    int kcount = 0;
    for (int i = 0; i < vsize && kcount < HALA_TEXT_MAX_VOCAB; i++) {
        if (hala_text__is_stopword(freq[i].word)) continue;
        if ((int)strlen(freq[i].word) <= 1) continue;
        strcpy(kws[kcount].word, freq[i].word);
        double tf = (double)freq[i].count / n;
        /* Approximate IDF: rarer words in this doc get higher score */
        double idf = log(1.0 + (double)n / freq[i].count);
        kws[kcount].score = tf * idf;
        kcount++;
    }
    qsort(kws, kcount, sizeof(HalaKeyword), hala_kw_cmp);
    int result = kcount < max_keywords ? kcount : max_keywords;
    memcpy(out, kws, result * sizeof(HalaKeyword));
    return result;
}

/* ================================================================
 * TextRank keyword extraction (simplified)
 * ================================================================ */

int hala_text_extract_keywords_textrank(
    char tokens[][HALA_TEXT_MAX_TOKEN_LEN], int n,
    HalaKeyword *out, int max_keywords, int window) {
    /* Build vocab (non-stopword) */
    char vocab[HALA_TEXT_MAX_VOCAB][HALA_TEXT_MAX_TOKEN_LEN];
    int vsize = 0;
    for (int i = 0; i < n && vsize < HALA_TEXT_MAX_VOCAB; i++) {
        if (hala_text__is_stopword(tokens[i])) continue;
        if ((int)strlen(tokens[i]) <= 1) continue;
        int found = 0;
        for (int v = 0; v < vsize; v++)
            if (strcmp(vocab[v], tokens[i]) == 0) { found = 1; break; }
        if (!found) {
            char lower[HALA_TEXT_MAX_TOKEN_LEN];
            hala_text__tolower_str(lower, tokens[i], HALA_TEXT_MAX_TOKEN_LEN);
            strcpy(vocab[vsize++], lower);
        }
    }
    if (vsize == 0) return 0;

    /* Build co-occurrence matrix */
    double *adj = (double *)calloc(vsize * vsize, sizeof(double));
    if (!adj) return 0;
    for (int i = 0; i < n; i++) {
        char li[HALA_TEXT_MAX_TOKEN_LEN];
        hala_text__tolower_str(li, tokens[i], HALA_TEXT_MAX_TOKEN_LEN);
        int vi = -1;
        for (int v = 0; v < vsize; v++)
            if (strcmp(vocab[v], li) == 0) { vi = v; break; }
        if (vi < 0) continue;
        for (int j = i + 1; j < n && j <= i + window; j++) {
            char lj[HALA_TEXT_MAX_TOKEN_LEN];
            hala_text__tolower_str(lj, tokens[j], HALA_TEXT_MAX_TOKEN_LEN);
            int vj = -1;
            for (int v = 0; v < vsize; v++)
                if (strcmp(vocab[v], lj) == 0) { vj = v; break; }
            if (vj < 0 || vj == vi) continue;
            adj[vi * vsize + vj] += 1.0;
            adj[vj * vsize + vi] += 1.0;
        }
    }

    /* PageRank iteration */
    double *scores = (double *)malloc(vsize * sizeof(double));
    double *new_scores = (double *)malloc(vsize * sizeof(double));
    if (!scores || !new_scores) { free(adj); free(scores); free(new_scores); return 0; }
    for (int i = 0; i < vsize; i++) scores[i] = 1.0;
    double d = 0.85;
    for (int iter = 0; iter < 30; iter++) {
        for (int i = 0; i < vsize; i++) {
            double sum = 0.0;
            for (int j = 0; j < vsize; j++) {
                if (adj[j * vsize + i] > 0) {
                    double out_sum = 0.0;
                    for (int k = 0; k < vsize; k++)
                        out_sum += adj[j * vsize + k];
                    if (out_sum > 0)
                        sum += adj[j * vsize + i] / out_sum * scores[j];
                }
            }
            new_scores[i] = (1.0 - d) + d * sum;
        }
        memcpy(scores, new_scores, vsize * sizeof(double));
    }

    HalaKeyword kws[HALA_TEXT_MAX_VOCAB];
    for (int i = 0; i < vsize; i++) {
        strcpy(kws[i].word, vocab[i]);
        kws[i].score = scores[i];
    }
    qsort(kws, vsize, sizeof(HalaKeyword), hala_kw_cmp);
    int result = vsize < max_keywords ? vsize : max_keywords;
    memcpy(out, kws, result * sizeof(HalaKeyword));
    free(adj); free(scores); free(new_scores);
    return result;
}

/* ================================================================
 * Extractive summarization (sentence scoring by keyword overlap)
 * ================================================================ */

int hala_text_extractive_summary(const char *text,
                                 char summary[][1024],
                                 int max_sentences) {
    /* Split into sentences */
    char sents[HALA_TEXT_MAX_SENTENCES][1024];
    int ns = hala_text_tokenize_sentences(text, sents, HALA_TEXT_MAX_SENTENCES);
    if (ns == 0) return 0;

    /* Tokenize full text for keyword extraction */
    char all_tokens[HALA_TEXT_MAX_TOKENS][HALA_TEXT_MAX_TOKEN_LEN];
    int nt = hala_text_tokenize_lower(text, all_tokens, HALA_TEXT_MAX_TOKENS);

    /* Get keywords */
    HalaKeyword kws[64];
    int nkw = hala_text_extract_keywords_tfidf(all_tokens, nt, kws, 64);

    /* Score each sentence */
    double *scores = (double *)calloc(ns, sizeof(double));
    int *indices = (int *)malloc(ns * sizeof(int));
    if (!scores || !indices) { free(scores); free(indices); return 0; }
    for (int i = 0; i < ns; i++) {
        indices[i] = i;
        char stokens[HALA_TEXT_MAX_TOKENS][HALA_TEXT_MAX_TOKEN_LEN];
        int snt = hala_text_tokenize_lower(sents[i], stokens, HALA_TEXT_MAX_TOKENS);
        for (int k = 0; k < nkw; k++) {
            for (int t = 0; t < snt; t++) {
                if (strcmp(stokens[t], kws[k].word) == 0) {
                    scores[i] += kws[k].score;
                    break;
                }
            }
        }
        /* Slight position bias: earlier sentences score higher */
        scores[i] *= (1.0 + 0.1 / (i + 1));
    }

    /* Sort indices by score descending */
    for (int i = 0; i < ns - 1; i++) {
        for (int j = i + 1; j < ns; j++) {
            if (scores[indices[j]] > scores[indices[i]]) {
                int tmp = indices[i]; indices[i] = indices[j]; indices[j] = tmp;
            }
        }
    }

    /* Pick top sentences, then sort by original order */
    int pick = ns < max_sentences ? ns : max_sentences;
    /* Sort picked indices by position */
    for (int i = 0; i < pick - 1; i++) {
        for (int j = i + 1; j < pick; j++) {
            if (indices[j] < indices[i]) {
                int tmp = indices[i]; indices[i] = indices[j]; indices[j] = tmp;
            }
        }
    }
    for (int i = 0; i < pick; i++)
        strcpy(summary[i], sents[indices[i]]);

    free(scores); free(indices);
    return pick;
}

/* ================================================================
 * Readability: Flesch-Kincaid Grade Level
 * ================================================================ */

static int hala_text__count_syllables(const char *word) {
    int count = 0, len = (int)strlen(word);
    int prev_vowel = 0;
    for (int i = 0; i < len; i++) {
        char c = tolower((unsigned char)word[i]);
        int is_v = (c=='a'||c=='e'||c=='i'||c=='o'||c=='u'||c=='y');
        if (is_v && !prev_vowel) count++;
        prev_vowel = is_v;
    }
    /* Silent e */
    if (len > 2 && tolower((unsigned char)word[len-1]) == 'e' && count > 1)
        count--;
    return count > 0 ? count : 1;
}

double hala_text_flesch_kincaid(const char *text) {
    char tokens[HALA_TEXT_MAX_TOKENS][HALA_TEXT_MAX_TOKEN_LEN];
    int nw = hala_text_tokenize(text, tokens, HALA_TEXT_MAX_TOKENS);
    if (nw == 0) return 0.0;

    int total_syllables = 0;
    for (int i = 0; i < nw; i++)
        total_syllables += hala_text__count_syllables(tokens[i]);

    /* Count sentences */
    int ns = 0;
    for (int i = 0; text[i]; i++)
        if (text[i] == '.' || text[i] == '!' || text[i] == '?') ns++;
    if (ns == 0) ns = 1;

    /* FK Grade Level */
    return 0.39 * ((double)nw / ns) + 11.8 * ((double)total_syllables / nw) - 15.59;
}

double hala_text_flesch_reading_ease(const char *text) {
    char tokens[HALA_TEXT_MAX_TOKENS][HALA_TEXT_MAX_TOKEN_LEN];
    int nw = hala_text_tokenize(text, tokens, HALA_TEXT_MAX_TOKENS);
    if (nw == 0) return 0.0;

    int total_syllables = 0;
    for (int i = 0; i < nw; i++)
        total_syllables += hala_text__count_syllables(tokens[i]);

    int ns = 0;
    for (int i = 0; text[i]; i++)
        if (text[i] == '.' || text[i] == '!' || text[i] == '?') ns++;
    if (ns == 0) ns = 1;

    return 206.835 - 1.015 * ((double)nw / ns) - 84.6 * ((double)total_syllables / nw);
}

/* ================================================================
 * Vocabulary richness metrics
 * ================================================================ */

double hala_text_type_token_ratio(char tokens[][HALA_TEXT_MAX_TOKEN_LEN], int n) {
    if (n == 0) return 0.0;
    char vocab[HALA_TEXT_MAX_VOCAB][HALA_TEXT_MAX_TOKEN_LEN];
    int vsize = 0;
    for (int i = 0; i < n && vsize < HALA_TEXT_MAX_VOCAB; i++) {
        int found = 0;
        for (int v = 0; v < vsize; v++)
            if (strcmp(vocab[v], tokens[i]) == 0) { found = 1; break; }
        if (!found) strcpy(vocab[vsize++], tokens[i]);
    }
    return (double)vsize / n;
}

double hala_text_hapax_legomena_ratio(char tokens[][HALA_TEXT_MAX_TOKEN_LEN], int n) {
    if (n == 0) return 0.0;
    HalaWordFreq freq[HALA_TEXT_MAX_VOCAB];
    int vsize = hala_text_word_freq(tokens, n, freq, HALA_TEXT_MAX_VOCAB);
    int hapax = 0;
    for (int i = 0; i < vsize; i++)
        if (freq[i].count == 1) hapax++;
    return (double)hapax / n;
}

/* ================================================================
 * Language detection (trigram-based heuristic)
 * ================================================================ */

typedef struct {
    const char *lang;
    const char *trigrams[20];
} HalaLangProfile;

static const HalaLangProfile HALA_LANG_PROFILES[] = {
    {"english", {"the"," th","he ","in ","an ","nd ","on ","ion","tio","ati",
                 "for","is ","ent","ing","er ","es ","ed "," an"," in"," of"}},
    {"spanish", {" de","de ","en "," la","la ","el "," el","os ","es "," en",
                 "ion","on ","aci","cion","nte"," co","al ","as ","do "," qu"}},
    {"french",  {" de","es ","le ","de ","ent","ion"," le"," la","la ","on ",
                 "tion","ment"," en","re ","les"," le"," co","ait","que"," qu"}},
    {"german",  {"en ","er "," de","der","die","ein","ich","sch","che","und",
                 " di"," ei","nd ","in ","ung","gen","eit","ine","den"," un"}},
    {"italian", {" di","di ","re "," la","la ","to ","che","he ","ell","del",
                 " de","le ","zione","one","ato","ent","per"," il","il "," co"}},
    {NULL, {NULL}}
};

const char *hala_text_detect_language(const char *text) {
    char lower[4096];
    hala_text__tolower_str(lower, text, 4096);
    int len = (int)strlen(lower);
    if (len < 10) return "unknown";

    double best_score = -1.0;
    const char *best_lang = "unknown";

    for (int p = 0; HALA_LANG_PROFILES[p].lang; p++) {
        int hits = 0;
        for (int t = 0; t < 20 && HALA_LANG_PROFILES[p].trigrams[t]; t++) {
            if (strstr(lower, HALA_LANG_PROFILES[p].trigrams[t]))
                hits++;
        }
        double score = (double)hits / 20.0;
        if (score > best_score) {
            best_score = score;
            best_lang = HALA_LANG_PROFILES[p].lang;
        }
    }
    return best_lang;
}

/* ================================================================
 * Hashing vectorizer
 * ================================================================ */

static unsigned int hala_text__fnv1a(const char *s) {
    unsigned int h = 2166136261u;
    for (; *s; s++) {
        h ^= (unsigned char)*s;
        h *= 16777619u;
    }
    return h;
}

void hala_text_hashing_vectorize(char tokens[][HALA_TEXT_MAX_TOKEN_LEN],
                                 int n, double *out, int n_features) {
    memset(out, 0, n_features * sizeof(double));
    for (int i = 0; i < n; i++) {
        unsigned int h = hala_text__fnv1a(tokens[i]);
        int idx = (int)(h % (unsigned int)n_features);
        /* Sign hash for variance reduction */
        double sign = ((h >> 16) & 1) ? 1.0 : -1.0;
        out[idx] += sign;
    }
}

/* ================================================================
 * Pad sequence
 * ================================================================ */

void hala_text_pad_sequence(int *seq, int seq_len,
                            int *out, int max_len, int pad_value,
                            int truncate_front) {
    if (seq_len >= max_len) {
        if (truncate_front)
            memcpy(out, seq + (seq_len - max_len), max_len * sizeof(int));
        else
            memcpy(out, seq, max_len * sizeof(int));
    } else {
        int pad_count = max_len - seq_len;
        for (int i = 0; i < pad_count; i++) out[i] = pad_value;
        memcpy(out + pad_count, seq, seq_len * sizeof(int));
    }
}

/* ================================================================
 * Tokens to integer IDs (vocabulary mapping)
 * ================================================================ */

int hala_text_build_vocab(char tokens[][HALA_TEXT_MAX_TOKEN_LEN], int n,
                          char vocab[][HALA_TEXT_MAX_TOKEN_LEN], int max_vocab) {
    int vsize = 0;
    for (int i = 0; i < n && vsize < max_vocab; i++) {
        int found = 0;
        for (int v = 0; v < vsize; v++)
            if (strcmp(vocab[v], tokens[i]) == 0) { found = 1; break; }
        if (!found) strcpy(vocab[vsize++], tokens[i]);
    }
    return vsize;
}

void hala_text_tokens_to_ids(char tokens[][HALA_TEXT_MAX_TOKEN_LEN], int n,
                             char vocab[][HALA_TEXT_MAX_TOKEN_LEN], int vsize,
                             int *ids, int unk_id) {
    for (int i = 0; i < n; i++) {
        ids[i] = unk_id;
        for (int v = 0; v < vsize; v++) {
            if (strcmp(tokens[i], vocab[v]) == 0) { ids[i] = v; break; }
        }
    }
}
