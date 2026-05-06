"""
HaLa Text Processing - Analysis

Provides word frequency, document similarity, keyword extraction, sentiment
analysis, readability scoring, extractive summarization, edit distance,
LCS, Jaccard/cosine similarity, BLEU, and ROUGE. All from scratch with numpy.
"""

from typing import List, Dict, Tuple, Set, Optional
import numpy as np
import re
from collections import Counter


# ===================================================================
# Helper tokenizer (avoids circular imports)
# ===================================================================

def _tokenize(text: str) -> List[str]:
    return re.findall(r'\b\w+\b', text.lower())


def _sentence_split(text: str) -> List[str]:
    """Split text into sentences."""
    parts = re.split(r'(?<=[.!?])\s+', text)
    return [s.strip() for s in parts if s.strip()]


# ===================================================================
# word_frequency
# ===================================================================

def word_frequency(text: str) -> Dict[str, int]:
    """
    Return a word -> count mapping for *text*.

    Parameters
    ----------
    text : str

    Returns
    -------
    dict[str, int]
    """
    tokens = _tokenize(text)
    return dict(Counter(tokens))


# ===================================================================
# document_similarity
# ===================================================================

def document_similarity(doc1: str, doc2: str, method: str = 'cosine') -> float:
    """
    Compute similarity between two documents.

    Parameters
    ----------
    doc1, doc2 : str
    method : str
        ``'cosine'`` (default), ``'jaccard'``, or ``'euclidean'``.

    Returns
    -------
    float
    """
    if method == 'jaccard':
        s1 = set(_tokenize(doc1))
        s2 = set(_tokenize(doc2))
        return jaccard_similarity(s1, s2)

    # Build a shared vocabulary and count vectors
    t1 = _tokenize(doc1)
    t2 = _tokenize(doc2)
    vocab = sorted(set(t1) | set(t2))
    w2i = {w: i for i, w in enumerate(vocab)}
    v1 = np.zeros(len(vocab))
    v2 = np.zeros(len(vocab))
    for w in t1:
        v1[w2i[w]] += 1
    for w in t2:
        v2[w2i[w]] += 1

    if method == 'cosine':
        return float(cosine_similarity(v1, v2))
    elif method == 'euclidean':
        return float(1.0 / (1.0 + np.linalg.norm(v1 - v2)))
    else:
        raise ValueError(f"Unknown similarity method: {method}")


# ===================================================================
# keyword_extraction
# ===================================================================

def keyword_extraction(text: str, n: int = 10,
                       method: str = 'tfidf') -> List[Tuple[str, float]]:
    """
    Extract top-*n* keywords from *text*.

    Parameters
    ----------
    text : str
    n : int
    method : str
        ``'tfidf'`` (default) or ``'textrank'``.

    Returns
    -------
    list[(str, float)]
    """
    if method == 'tfidf':
        return _keywords_tfidf(text, n)
    elif method == 'textrank':
        return _keywords_textrank(text, n)
    else:
        raise ValueError(f"Unknown keyword method: {method}")


def _keywords_tfidf(text: str, n: int) -> List[Tuple[str, float]]:
    """TF-IDF based keyword extraction (single-document heuristic)."""
    sentences = _sentence_split(text)
    if not sentences:
        return []

    # Treat each sentence as a "document"
    from hala.text.vectorization import TfidfVectorizer
    tv = TfidfVectorizer()
    mat = tv.fit_transform(sentences)
    names = tv.get_feature_names()

    # Average TF-IDF across sentences
    avg = np.mean(mat, axis=0)
    top_idx = np.argsort(avg)[::-1][:n]
    return [(names[i], float(avg[i])) for i in top_idx]


def _keywords_textrank(text: str, n: int, window: int = 4) -> List[Tuple[str, float]]:
    """TextRank keyword extraction."""
    # Simple stop words for filtering
    stop = {
        'a', 'an', 'the', 'and', 'or', 'but', 'in', 'on', 'at', 'to', 'for',
        'of', 'with', 'by', 'is', 'was', 'are', 'were', 'be', 'been', 'have',
        'has', 'had', 'do', 'does', 'did', 'it', 'its', 'this', 'that', 'i',
        'you', 'he', 'she', 'we', 'they', 'me', 'him', 'her', 'us', 'them',
        'my', 'your', 'his', 'our', 'their', 'not', 'no', 'so', 'as',
    }
    tokens = [t for t in _tokenize(text) if t not in stop and len(t) > 1]
    if not tokens:
        return []

    vocab = sorted(set(tokens))
    w2i = {w: i for i, w in enumerate(vocab)}
    V = len(vocab)

    # Co-occurrence matrix
    adj = np.zeros((V, V), dtype=np.float64)
    for i in range(len(tokens)):
        for j in range(i + 1, min(i + window, len(tokens))):
            a, b = w2i[tokens[i]], w2i[tokens[j]]
            adj[a, b] += 1
            adj[b, a] += 1

    # PageRank iteration
    d = 0.85
    scores = np.ones(V) / V
    for _ in range(30):
        new_scores = np.zeros(V)
        for i in range(V):
            for j in range(V):
                if adj[j, i] > 0:
                    out_sum = adj[j].sum()
                    if out_sum > 0:
                        new_scores[i] += d * scores[j] * adj[j, i] / out_sum
            new_scores[i] += (1 - d) / V
        scores = new_scores

    top_idx = np.argsort(scores)[::-1][:n]
    return [(vocab[i], float(scores[i])) for i in top_idx]


# ===================================================================
# sentiment_score
# ===================================================================

_POSITIVE_WORDS = {
    'good', 'great', 'excellent', 'amazing', 'wonderful', 'fantastic',
    'awesome', 'love', 'like', 'best', 'happy', 'beautiful', 'nice',
    'perfect', 'brilliant', 'superb', 'outstanding', 'positive', 'joy',
    'delight', 'pleased', 'glad', 'terrific', 'marvelous', 'enjoy',
    'impressive', 'remarkable', 'splendid', 'fine', 'cool', 'fun',
}

_NEGATIVE_WORDS = {
    'bad', 'terrible', 'awful', 'horrible', 'poor', 'worst', 'hate',
    'dislike', 'ugly', 'negative', 'disappointing', 'sad', 'angry',
    'boring', 'stupid', 'useless', 'wrong', 'fail', 'failure', 'dreadful',
    'annoying', 'disgusting', 'miserable', 'pathetic', 'lousy', 'painful',
    'unpleasant', 'inferior', 'mediocre', 'dull', 'weak', 'nasty',
}


def sentiment_score(text: str) -> Dict[str, object]:
    """
    Simple rule-based sentiment analysis using positive/negative word lists.

    Returns
    -------
    dict with keys ``'label'`` (str), ``'score'`` (float in [-1, 1]),
    ``'positive'`` (int), ``'negative'`` (int).
    """
    tokens = _tokenize(text)
    pos = sum(1 for t in tokens if t in _POSITIVE_WORDS)
    neg = sum(1 for t in tokens if t in _NEGATIVE_WORDS)
    total = pos + neg
    if total == 0:
        score = 0.0
        label = 'neutral'
    else:
        score = (pos - neg) / total
        label = 'positive' if score > 0.05 else ('negative' if score < -0.05 else 'neutral')
    return {'label': label, 'score': score, 'positive': pos, 'negative': neg}


# ===================================================================
# readability_score  (Flesch-Kincaid)
# ===================================================================

def _count_syllables(word: str) -> int:
    """Estimate syllable count for an English word."""
    word = word.lower().strip()
    if not word:
        return 0
    vowels = 'aeiouy'
    count = 0
    prev_vowel = False
    for ch in word:
        is_vowel = ch in vowels
        if is_vowel and not prev_vowel:
            count += 1
        prev_vowel = is_vowel
    # Silent e
    if word.endswith('e') and count > 1:
        count -= 1
    return max(count, 1)


def readability_score(text: str) -> Dict[str, float]:
    """
    Compute Flesch-Kincaid readability metrics.

    Returns
    -------
    dict with ``'flesch_reading_ease'`` and ``'flesch_kincaid_grade'``.
    """
    sentences = _sentence_split(text)
    words = _tokenize(text)
    n_sentences = max(len(sentences), 1)
    n_words = max(len(words), 1)
    n_syllables = sum(_count_syllables(w) for w in words)

    # Flesch Reading Ease
    fre = 206.835 - 1.015 * (n_words / n_sentences) - 84.6 * (n_syllables / n_words)
    # Flesch-Kincaid Grade Level
    fkgl = 0.39 * (n_words / n_sentences) + 11.8 * (n_syllables / n_words) - 15.59

    return {
        'flesch_reading_ease': float(fre),
        'flesch_kincaid_grade': float(fkgl),
    }


# ===================================================================
# text_summary  (extractive, TextRank-like)
# ===================================================================

def text_summary(text: str, n_sentences: int = 3) -> str:
    """
    Extractive summarization using a TextRank-like sentence scoring.

    Sentences are ranked by cosine similarity to the document centroid
    (TF-IDF space) and the top *n_sentences* are returned in original order.

    Parameters
    ----------
    text : str
    n_sentences : int

    Returns
    -------
    str
    """
    sentences = _sentence_split(text)
    if len(sentences) <= n_sentences:
        return text

    from hala.text.vectorization import TfidfVectorizer
    tv = TfidfVectorizer()
    mat = tv.fit_transform(sentences)

    centroid = np.mean(mat, axis=0)
    c_norm = np.linalg.norm(centroid)
    if c_norm == 0:
        return ' '.join(sentences[:n_sentences])

    scores = []
    for i in range(len(sentences)):
        row = mat[i]
        r_norm = np.linalg.norm(row)
        sim = np.dot(row, centroid) / (r_norm * c_norm) if r_norm > 0 else 0.0
        scores.append((i, sim))

    scores.sort(key=lambda x: x[1], reverse=True)
    selected = sorted([s[0] for s in scores[:n_sentences]])
    return ' '.join(sentences[i] for i in selected)


# ===================================================================
# edit_distance  (Levenshtein)
# ===================================================================

def edit_distance(s1: str, s2: str) -> int:
    """
    Compute the Levenshtein (edit) distance between two strings.

    Uses a full dynamic-programming table backed by numpy for speed.

    Parameters
    ----------
    s1, s2 : str

    Returns
    -------
    int
    """
    m, n = len(s1), len(s2)
    dp = np.zeros((m + 1, n + 1), dtype=np.int64)
    dp[:, 0] = np.arange(m + 1)
    dp[0, :] = np.arange(n + 1)

    for i in range(1, m + 1):
        for j in range(1, n + 1):
            cost = 0 if s1[i - 1] == s2[j - 1] else 1
            dp[i, j] = min(dp[i - 1, j] + 1,
                           dp[i, j - 1] + 1,
                           dp[i - 1, j - 1] + cost)
    return int(dp[m, n])


# ===================================================================
# longest_common_subsequence
# ===================================================================

def longest_common_subsequence(s1: str, s2: str) -> str:
    """
    Return the longest common subsequence of *s1* and *s2*.

    Parameters
    ----------
    s1, s2 : str

    Returns
    -------
    str
    """
    m, n = len(s1), len(s2)
    dp = np.zeros((m + 1, n + 1), dtype=np.int64)

    for i in range(1, m + 1):
        for j in range(1, n + 1):
            if s1[i - 1] == s2[j - 1]:
                dp[i, j] = dp[i - 1, j - 1] + 1
            else:
                dp[i, j] = max(dp[i - 1, j], dp[i, j - 1])

    # Backtrack to recover the subsequence
    lcs = []
    i, j = m, n
    while i > 0 and j > 0:
        if s1[i - 1] == s2[j - 1]:
            lcs.append(s1[i - 1])
            i -= 1
            j -= 1
        elif dp[i - 1, j] >= dp[i, j - 1]:
            i -= 1
        else:
            j -= 1
    return ''.join(reversed(lcs))


# ===================================================================
# jaccard_similarity
# ===================================================================

def jaccard_similarity(set1: Set, set2: Set) -> float:
    """
    Jaccard similarity coefficient: |A & B| / |A | B|.

    Parameters
    ----------
    set1, set2 : set

    Returns
    -------
    float in [0, 1]
    """
    intersection = len(set1 & set2)
    union = len(set1 | set2)
    return intersection / union if union > 0 else 0.0


# ===================================================================
# cosine_similarity
# ===================================================================

def cosine_similarity(vec1: np.ndarray, vec2: np.ndarray) -> float:
    """
    Cosine similarity between two vectors.

    Parameters
    ----------
    vec1, vec2 : np.ndarray

    Returns
    -------
    float in [-1, 1]
    """
    vec1 = np.asarray(vec1, dtype=np.float64)
    vec2 = np.asarray(vec2, dtype=np.float64)
    n1 = np.linalg.norm(vec1)
    n2 = np.linalg.norm(vec2)
    if n1 == 0 or n2 == 0:
        return 0.0
    return float(np.dot(vec1, vec2) / (n1 * n2))


# ===================================================================
# bleu_score
# ===================================================================

def bleu_score(reference: str, hypothesis: str,
               max_n: int = 4) -> float:
    """
    Compute corpus-level BLEU score (single reference).

    Uses modified n-gram precision for n = 1..max_n with a brevity penalty.

    Parameters
    ----------
    reference : str
    hypothesis : str
    max_n : int

    Returns
    -------
    float in [0, 1]
    """
    ref_tokens = _tokenize(reference)
    hyp_tokens = _tokenize(hypothesis)

    if len(hyp_tokens) == 0:
        return 0.0

    # Brevity penalty
    bp = min(1.0, np.exp(1 - len(ref_tokens) / len(hyp_tokens)))

    log_avg = 0.0
    weight = 1.0 / max_n

    for n in range(1, max_n + 1):
        ref_ngrams = Counter()
        hyp_ngrams = Counter()
        for i in range(len(ref_tokens) - n + 1):
            ref_ngrams[tuple(ref_tokens[i:i + n])] += 1
        for i in range(len(hyp_tokens) - n + 1):
            hyp_ngrams[tuple(hyp_tokens[i:i + n])] += 1

        # Clipped counts
        clipped = 0
        total = 0
        for ng, count in hyp_ngrams.items():
            clipped += min(count, ref_ngrams.get(ng, 0))
            total += count

        if total == 0:
            return 0.0

        precision = clipped / total
        if precision == 0:
            return 0.0
        log_avg += weight * np.log(precision)

    return float(bp * np.exp(log_avg))


# ===================================================================
# rouge_score
# ===================================================================

def rouge_score(reference: str, hypothesis: str) -> Dict[str, Dict[str, float]]:
    """
    Compute ROUGE-1, ROUGE-2, and ROUGE-L scores.

    Returns
    -------
    dict with keys ``'rouge1'``, ``'rouge2'``, ``'rougeL'``, each containing
    ``'precision'``, ``'recall'``, ``'f1'``.
    """
    ref_tokens = _tokenize(reference)
    hyp_tokens = _tokenize(hypothesis)

    def _rouge_n(ref: List[str], hyp: List[str], n: int) -> Dict[str, float]:
        ref_ng = Counter(tuple(ref[i:i + n]) for i in range(len(ref) - n + 1))
        hyp_ng = Counter(tuple(hyp[i:i + n]) for i in range(len(hyp) - n + 1))
        overlap = 0
        for ng, cnt in hyp_ng.items():
            overlap += min(cnt, ref_ng.get(ng, 0))
        ref_total = max(sum(ref_ng.values()), 1)
        hyp_total = max(sum(hyp_ng.values()), 1)
        p = overlap / hyp_total
        r = overlap / ref_total
        f1 = 2 * p * r / (p + r) if (p + r) > 0 else 0.0
        return {'precision': p, 'recall': r, 'f1': f1}

    # ROUGE-L via LCS length
    def _lcs_length(a: List[str], b: List[str]) -> int:
        m, n = len(a), len(b)
        dp = np.zeros((m + 1, n + 1), dtype=np.int64)
        for i in range(1, m + 1):
            for j in range(1, n + 1):
                if a[i - 1] == b[j - 1]:
                    dp[i, j] = dp[i - 1, j - 1] + 1
                else:
                    dp[i, j] = max(dp[i - 1, j], dp[i, j - 1])
        return int(dp[m, n])

    lcs_len = _lcs_length(ref_tokens, hyp_tokens)
    p_l = lcs_len / max(len(hyp_tokens), 1)
    r_l = lcs_len / max(len(ref_tokens), 1)
    f_l = 2 * p_l * r_l / (p_l + r_l) if (p_l + r_l) > 0 else 0.0

    return {
        'rouge1': _rouge_n(ref_tokens, hyp_tokens, 1),
        'rouge2': _rouge_n(ref_tokens, hyp_tokens, 2),
        'rougeL': {'precision': p_l, 'recall': r_l, 'f1': f_l},
    }
