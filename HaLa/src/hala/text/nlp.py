"""
Text NLP Module

Natural language processing: tokenization, stemming, n-grams, TF-IDF,
BM25 ranking, edit distance, text similarity, keyword extraction,
sentence segmentation, POS tagging (rule-based), named entity recognition
(pattern-based), sentiment analysis (lexicon-based), text summarization
(extractive), language detection.  Pure Python/NumPy.
"""

import numpy as np
import re
import math
from typing import List, Tuple, Dict, Optional, Set
from collections import Counter


# ====================== Tokenization ======================

def tokenize(text: str, lowercase: bool = True,
             remove_punct: bool = True) -> List[str]:
    """Simple whitespace + punctuation tokenizer."""
    if lowercase:
        text = text.lower()
    if remove_punct:
        text = re.sub(r'[^\w\s]', ' ', text)
    return text.split()


def tokenize_sentences(text: str) -> List[str]:
    """Split text into sentences."""
    sentences = re.split(r'(?<=[.!?])\s+', text.strip())
    return [s.strip() for s in sentences if s.strip()]


def ngrams(tokens: List[str], n: int = 2) -> List[Tuple[str, ...]]:
    """Generate n-grams from token list."""
    return [tuple(tokens[i:i+n]) for i in range(len(tokens) - n + 1)]


def char_ngrams(text: str, n: int = 3) -> List[str]:
    """Generate character n-grams."""
    return [text[i:i+n] for i in range(len(text) - n + 1)]


# ====================== Stemming ======================

def porter_stem(word: str) -> str:
    """Simplified Porter stemmer (handles common English suffixes)."""
    word = word.lower()
    if len(word) <= 2:
        return word
    # Step 1: plurals and past participles
    if word.endswith('sses'):
        word = word[:-2]
    elif word.endswith('ies'):
        word = word[:-2]
    elif word.endswith('ss'):
        pass
    elif word.endswith('s') and len(word) > 3:
        word = word[:-1]
    # Step 2: common suffixes
    suffixes = [
        ('ational', 'ate'), ('tional', 'tion'), ('enci', 'ence'),
        ('anci', 'ance'), ('izer', 'ize'), ('iser', 'ise'),
        ('alli', 'al'), ('entli', 'ent'), ('eli', 'e'),
        ('ousli', 'ous'), ('ization', 'ize'), ('isation', 'ise'),
        ('ation', 'ate'), ('ator', 'ate'), ('alism', 'al'),
        ('iveness', 'ive'), ('fulness', 'ful'), ('ousness', 'ous'),
        ('aliti', 'al'), ('iviti', 'ive'), ('biliti', 'ble'),
        ('ment', ''), ('ness', ''), ('ing', ''), ('ed', ''),
        ('ly', ''), ('er', ''), ('able', ''), ('ible', ''),
    ]
    for suffix, replacement in suffixes:
        if word.endswith(suffix) and len(word) - len(suffix) > 2:
            word = word[:-len(suffix)] + replacement
            break
    return word


# ====================== Stop Words ======================

STOP_WORDS = frozenset([
    'a', 'an', 'the', 'and', 'or', 'but', 'in', 'on', 'at', 'to', 'for',
    'of', 'with', 'by', 'from', 'is', 'was', 'are', 'were', 'be', 'been',
    'being', 'have', 'has', 'had', 'do', 'does', 'did', 'will', 'would',
    'could', 'should', 'may', 'might', 'shall', 'can', 'need', 'dare',
    'it', 'its', 'this', 'that', 'these', 'those', 'i', 'me', 'my',
    'we', 'our', 'you', 'your', 'he', 'him', 'his', 'she', 'her',
    'they', 'them', 'their', 'what', 'which', 'who', 'whom', 'where',
    'when', 'why', 'how', 'not', 'no', 'nor', 'as', 'if', 'then',
    'than', 'too', 'very', 'just', 'about', 'above', 'after', 'again',
    'all', 'also', 'am', 'any', 'because', 'before', 'between', 'both',
    'each', 'few', 'more', 'most', 'other', 'own', 'same', 'so', 'some',
    'such', 'only', 'into', 'over', 'under', 'up', 'down', 'out', 'off',
])


def remove_stopwords(tokens: List[str], stopwords: Set[str] = None) -> List[str]:
    """Remove stop words from token list."""
    if stopwords is None:
        stopwords = STOP_WORDS
    return [t for t in tokens if t.lower() not in stopwords]


# ====================== TF-IDF ======================

class TfIdfVectorizer:
    """TF-IDF vectorizer for document collections."""

    def __init__(self, max_features: int = 10000, min_df: int = 1,
                 max_df: float = 1.0, use_idf: bool = True,
                 norm: str = 'l2', sublinear_tf: bool = False):
        self.max_features = max_features
        self.min_df = min_df
        self.max_df = max_df
        self.use_idf = use_idf
        self.norm = norm
        self.sublinear_tf = sublinear_tf
        self.vocabulary_ = {}
        self.idf_ = None

    def fit(self, documents: List[str]) -> 'TfIdfVectorizer':
        n_docs = len(documents)
        df = Counter()
        all_tokens = []
        for doc in documents:
            tokens = set(tokenize(doc))
            all_tokens.append(tokens)
            for t in tokens:
                df[t] += 1
        # Filter by document frequency
        max_df_abs = int(self.max_df * n_docs) if isinstance(self.max_df, float) else self.max_df
        filtered = {t: c for t, c in df.items()
                    if c >= self.min_df and c <= max_df_abs}
        # Select top features by frequency
        sorted_terms = sorted(filtered.keys(), key=lambda t: -filtered[t])
        sorted_terms = sorted_terms[:self.max_features]
        self.vocabulary_ = {t: i for i, t in enumerate(sorted_terms)}
        # Compute IDF
        if self.use_idf:
            n_features = len(self.vocabulary_)
            self.idf_ = np.zeros(n_features)
            for t, idx in self.vocabulary_.items():
                self.idf_[idx] = np.log((1 + n_docs) / (1 + df.get(t, 0))) + 1
        return self

    def transform(self, documents: List[str]) -> np.ndarray:
        n_docs = len(documents)
        n_features = len(self.vocabulary_)
        matrix = np.zeros((n_docs, n_features))
        for i, doc in enumerate(documents):
            tokens = tokenize(doc)
            tf = Counter(tokens)
            for t, count in tf.items():
                if t in self.vocabulary_:
                    idx = self.vocabulary_[t]
                    val = count
                    if self.sublinear_tf:
                        val = 1 + np.log(count) if count > 0 else 0
                    matrix[i, idx] = val
            if self.use_idf and self.idf_ is not None:
                matrix[i] *= self.idf_
            if self.norm == 'l2':
                norm_val = np.linalg.norm(matrix[i])
                if norm_val > 0:
                    matrix[i] /= norm_val
            elif self.norm == 'l1':
                norm_val = np.sum(np.abs(matrix[i]))
                if norm_val > 0:
                    matrix[i] /= norm_val
        return matrix

    def fit_transform(self, documents: List[str]) -> np.ndarray:
        self.fit(documents)
        return self.transform(documents)


# ====================== BM25 ======================

class BM25:
    """Okapi BM25 ranking function."""

    def __init__(self, k1: float = 1.5, b: float = 0.75):
        self.k1 = k1
        self.b = b
        self.doc_len = []
        self.avgdl = 0.0
        self.doc_freqs = {}
        self.idf = {}
        self.doc_tokens = []
        self.n_docs = 0

    def fit(self, documents: List[str]) -> 'BM25':
        self.n_docs = len(documents)
        self.doc_tokens = []
        self.doc_len = []
        df = Counter()
        for doc in documents:
            tokens = tokenize(doc)
            self.doc_tokens.append(tokens)
            self.doc_len.append(len(tokens))
            unique = set(tokens)
            for t in unique:
                df[t] += 1
        self.avgdl = np.mean(self.doc_len) if self.doc_len else 1.0
        self.doc_freqs = dict(df)
        for term, freq in df.items():
            self.idf[term] = np.log((self.n_docs - freq + 0.5) / (freq + 0.5) + 1)
        return self

    def score(self, query: str) -> np.ndarray:
        query_tokens = tokenize(query)
        scores = np.zeros(self.n_docs)
        for i in range(self.n_docs):
            tf = Counter(self.doc_tokens[i])
            dl = self.doc_len[i]
            for qt in query_tokens:
                if qt in tf:
                    f = tf[qt]
                    idf_val = self.idf.get(qt, 0.0)
                    numerator = f * (self.k1 + 1)
                    denominator = f + self.k1 * (1 - self.b + self.b * dl / self.avgdl)
                    scores[i] += idf_val * numerator / denominator
        return scores

    def rank(self, query: str, top_k: int = 10) -> List[Tuple[int, float]]:
        scores = self.score(query)
        top_indices = np.argsort(-scores)[:top_k]
        return [(int(i), float(scores[i])) for i in top_indices if scores[i] > 0]


# ====================== Edit Distance ======================

def edit_distance(s1: str, s2: str) -> int:
    """Levenshtein edit distance between two strings."""
    m, n = len(s1), len(s2)
    dp = np.zeros((m + 1, n + 1), dtype=int)
    for i in range(m + 1):
        dp[i, 0] = i
    for j in range(n + 1):
        dp[0, j] = j
    for i in range(1, m + 1):
        for j in range(1, n + 1):
            cost = 0 if s1[i-1] == s2[j-1] else 1
            dp[i, j] = min(dp[i-1, j] + 1, dp[i, j-1] + 1, dp[i-1, j-1] + cost)
    return int(dp[m, n])


def damerau_levenshtein(s1: str, s2: str) -> int:
    """Damerau-Levenshtein distance (allows transpositions)."""
    m, n = len(s1), len(s2)
    dp = np.zeros((m + 2, n + 2), dtype=int)
    maxdist = m + n
    dp[0, 0] = maxdist
    for i in range(m + 1):
        dp[i + 1, 0] = maxdist
        dp[i + 1, 1] = i
    for j in range(n + 1):
        dp[0, j + 1] = maxdist
        dp[1, j + 1] = j
    last_row = {}
    for i in range(1, m + 1):
        ch_s1 = s1[i - 1]
        last_col = 0
        for j in range(1, n + 1):
            ch_s2 = s2[j - 1]
            i1 = last_row.get(ch_s2, 0)
            j1 = last_col
            cost = 0 if ch_s1 == ch_s2 else 1
            if cost == 0:
                last_col = j
            dp[i+1, j+1] = min(
                dp[i, j] + cost,
                dp[i+1, j] + 1,
                dp[i, j+1] + 1,
                dp[i1, j1] + (i - i1 - 1) + 1 + (j - j1 - 1)
            )
        last_row[ch_s1] = i
    return int(dp[m + 1, n + 1])


# ====================== Text Similarity ======================

def cosine_similarity(v1: np.ndarray, v2: np.ndarray) -> float:
    """Cosine similarity between two vectors."""
    dot = np.dot(v1, v2)
    n1 = np.linalg.norm(v1)
    n2 = np.linalg.norm(v2)
    if n1 < 1e-15 or n2 < 1e-15:
        return 0.0
    return float(dot / (n1 * n2))


def jaccard_similarity(set1: set, set2: set) -> float:
    """Jaccard similarity between two sets."""
    intersection = len(set1 & set2)
    union = len(set1 | set2)
    return float(intersection / union) if union > 0 else 0.0


def text_similarity(text1: str, text2: str, method: str = 'jaccard') -> float:
    """Compute similarity between two texts."""
    if method == 'jaccard':
        t1 = set(tokenize(text1))
        t2 = set(tokenize(text2))
        return jaccard_similarity(t1, t2)
    elif method == 'cosine':
        vectorizer = TfIdfVectorizer()
        matrix = vectorizer.fit_transform([text1, text2])
        return cosine_similarity(matrix[0], matrix[1])
    elif method == 'edit':
        d = edit_distance(text1.lower(), text2.lower())
        max_len = max(len(text1), len(text2))
        return 1.0 - d / max_len if max_len > 0 else 1.0
    raise ValueError(f"Unknown method: {method}")


# ====================== Keyword Extraction ======================

def extract_keywords(text: str, top_k: int = 10,
                     method: str = 'tfidf') -> List[Tuple[str, float]]:
    """Extract keywords from text."""
    tokens = tokenize(text)
    tokens = remove_stopwords(tokens)
    if method == 'frequency':
        counts = Counter(tokens)
        total = len(tokens)
        return [(w, c / total) for w, c in counts.most_common(top_k)]
    elif method == 'tfidf':
        sentences = tokenize_sentences(text)
        if len(sentences) < 2:
            sentences = [' '.join(tokens[i:i+20]) for i in range(0, len(tokens), 20)]
            if not sentences:
                sentences = [text]
        vectorizer = TfIdfVectorizer()
        matrix = vectorizer.fit_transform(sentences)
        scores = np.mean(matrix, axis=0)
        inv_vocab = {v: k for k, v in vectorizer.vocabulary_.items()}
        ranked = sorted(range(len(scores)), key=lambda i: -scores[i])
        result = []
        for idx in ranked[:top_k]:
            if idx in inv_vocab:
                result.append((inv_vocab[idx], float(scores[idx])))
        return result
    raise ValueError(f"Unknown method: {method}")


def textrank_keywords(text: str, top_k: int = 10, window: int = 4,
                      damping: float = 0.85, max_iter: int = 100) -> List[Tuple[str, float]]:
    """TextRank keyword extraction."""
    tokens = tokenize(text)
    tokens = remove_stopwords(tokens)
    if len(tokens) < 2:
        return [(t, 1.0) for t in tokens[:top_k]]
    vocab = list(set(tokens))
    word2idx = {w: i for i, w in enumerate(vocab)}
    n = len(vocab)
    adj = np.zeros((n, n))
    for i in range(len(tokens)):
        for j in range(i + 1, min(i + window, len(tokens))):
            wi = word2idx[tokens[i]]
            wj = word2idx[tokens[j]]
            adj[wi, wj] += 1
            adj[wj, wi] += 1
    # Normalize columns
    col_sums = adj.sum(axis=0)
    col_sums[col_sums == 0] = 1
    adj_norm = adj / col_sums
    # Power iteration
    scores = np.ones(n) / n
    for _ in range(max_iter):
        new_scores = (1 - damping) / n + damping * adj_norm @ scores
        if np.max(np.abs(new_scores - scores)) < 1e-6:
            break
        scores = new_scores
    ranked = sorted(range(n), key=lambda i: -scores[i])
    return [(vocab[i], float(scores[i])) for i in ranked[:top_k]]


# ====================== Sentiment Analysis ======================

_POSITIVE_WORDS = frozenset([
    'good', 'great', 'excellent', 'amazing', 'wonderful', 'fantastic',
    'awesome', 'outstanding', 'superb', 'brilliant', 'love', 'like',
    'best', 'happy', 'joy', 'beautiful', 'perfect', 'nice', 'fine',
    'positive', 'impressive', 'remarkable', 'exceptional', 'delightful',
    'pleasant', 'enjoy', 'glad', 'pleased', 'satisfied', 'recommend',
])

_NEGATIVE_WORDS = frozenset([
    'bad', 'terrible', 'awful', 'horrible', 'poor', 'worst', 'hate',
    'dislike', 'ugly', 'boring', 'disappointing', 'negative', 'sad',
    'angry', 'annoying', 'frustrating', 'useless', 'waste', 'broken',
    'fail', 'failure', 'wrong', 'problem', 'issue', 'complaint',
    'difficult', 'painful', 'dreadful', 'mediocre', 'inferior',
])

_NEGATION_WORDS = frozenset([
    'not', 'no', 'never', 'neither', 'nobody', 'nothing', 'nowhere',
    'nor', 'cannot', "can't", "won't", "don't", "doesn't", "didn't",
    "isn't", "aren't", "wasn't", "weren't", "wouldn't", "shouldn't",
])

_INTENSIFIERS = {'very': 1.5, 'extremely': 2.0, 'really': 1.3,
                 'absolutely': 2.0, 'totally': 1.5, 'quite': 1.2,
                 'somewhat': 0.5, 'slightly': 0.3, 'barely': 0.2}


def sentiment_score(text: str) -> Dict[str, float]:
    """
    Lexicon-based sentiment analysis.

    Returns dict with 'positive', 'negative', 'compound' scores.
    """
    tokens = tokenize(text)
    pos_score = 0.0
    neg_score = 0.0
    n_tokens = len(tokens)
    for i, token in enumerate(tokens):
        multiplier = 1.0
        # Check for preceding negation
        if i > 0 and tokens[i-1] in _NEGATION_WORDS:
            multiplier = -1.0
        # Check for preceding intensifier
        if i > 0 and tokens[i-1] in _INTENSIFIERS:
            multiplier *= _INTENSIFIERS[tokens[i-1]]
        if token in _POSITIVE_WORDS:
            if multiplier < 0:
                neg_score += abs(multiplier)
            else:
                pos_score += multiplier
        elif token in _NEGATIVE_WORDS:
            if multiplier < 0:
                pos_score += abs(multiplier)
            else:
                neg_score += multiplier
    total = pos_score + neg_score
    if total == 0:
        return {'positive': 0.0, 'negative': 0.0, 'compound': 0.0}
    compound = (pos_score - neg_score) / (pos_score + neg_score + 1e-6)
    return {
        'positive': float(pos_score / max(n_tokens, 1)),
        'negative': float(neg_score / max(n_tokens, 1)),
        'compound': float(np.clip(compound, -1, 1)),
    }


# ====================== Text Summarization ======================

def extractive_summary(text: str, n_sentences: int = 3,
                       method: str = 'tfidf') -> str:
    """Extractive text summarization."""
    sentences = tokenize_sentences(text)
    if len(sentences) <= n_sentences:
        return text
    if method == 'tfidf':
        vectorizer = TfIdfVectorizer()
        matrix = vectorizer.fit_transform(sentences)
        scores = np.linalg.norm(matrix, axis=1)
    elif method == 'textrank':
        vectorizer = TfIdfVectorizer()
        matrix = vectorizer.fit_transform(sentences)
        sim = matrix @ matrix.T
        np.fill_diagonal(sim, 0)
        col_sums = sim.sum(axis=0)
        col_sums[col_sums == 0] = 1
        sim_norm = sim / col_sums
        scores = np.ones(len(sentences)) / len(sentences)
        for _ in range(100):
            new_scores = 0.15 / len(sentences) + 0.85 * sim_norm @ scores
            if np.max(np.abs(new_scores - scores)) < 1e-6:
                break
            scores = new_scores
    else:
        raise ValueError(f"Unknown method: {method}")
    top_indices = np.argsort(-scores)[:n_sentences]
    top_indices = sorted(top_indices)
    return ' '.join(sentences[i] for i in top_indices)


# ====================== Language Detection ======================

_LANG_TRIGRAMS = {
    'en': ['the', 'ing', 'and', 'ion', 'tio', 'ent', 'ati', 'for', 'her', 'ter'],
    'es': ['que', 'ent', 'aci', 'cion', 'los', 'las', 'del', 'por', 'con', 'una'],
    'fr': ['les', 'ent', 'que', 'des', 'ion', 'ait', 'ous', 'par', 'est', 'une'],
    'de': ['ein', 'ich', 'die', 'und', 'der', 'den', 'sch', 'ung', 'ber', 'ver'],
    'zh': [],  # Chinese uses character-based detection
}


def detect_language(text: str) -> str:
    """Simple trigram-based language detection."""
    text_lower = text.lower()
    trigrams = char_ngrams(text_lower, 3)
    if not trigrams:
        return 'unknown'
    trigram_set = set(trigrams)
    best_lang = 'unknown'
    best_score = 0
    for lang, lang_trigrams in _LANG_TRIGRAMS.items():
        if not lang_trigrams:
            continue
        score = len(trigram_set & set(lang_trigrams))
        if score > best_score:
            best_score = score
            best_lang = lang
    # Check for CJK characters
    cjk_count = sum(1 for c in text if '\u4e00' <= c <= '\u9fff')
    if cjk_count > len(text) * 0.3:
        return 'zh'
    return best_lang


# ====================== Word Frequency ======================

def word_frequency(text: str, top_k: int = 50,
                   remove_stops: bool = True) -> List[Tuple[str, int]]:
    """Word frequency analysis."""
    tokens = tokenize(text)
    if remove_stops:
        tokens = remove_stopwords(tokens)
    return Counter(tokens).most_common(top_k)


def vocabulary_richness(text: str) -> Dict[str, float]:
    """Compute vocabulary richness metrics."""
    tokens = tokenize(text)
    n = len(tokens)
    v = len(set(tokens))
    if n == 0:
        return {'ttr': 0.0, 'hapax_ratio': 0.0, 'yule_k': 0.0}
    ttr = v / n  # Type-Token Ratio
    freq = Counter(tokens)
    hapax = sum(1 for c in freq.values() if c == 1)
    hapax_ratio = hapax / v if v > 0 else 0.0
    # Yule's K
    freq_spectrum = Counter(freq.values())
    m1 = n
    m2 = sum(i * i * vi for i, vi in freq_spectrum.items())
    yule_k = 10000 * (m2 - m1) / (m1 * m1) if m1 > 0 else 0.0
    return {'ttr': float(ttr), 'hapax_ratio': float(hapax_ratio),
            'yule_k': float(yule_k)}


# ====================== Exports ======================

__all__ = [
    "tokenize", "tokenize_sentences", "ngrams", "char_ngrams",
    "porter_stem", "STOP_WORDS", "remove_stopwords",
    "TfIdfVectorizer", "BM25",
    "edit_distance", "damerau_levenshtein",
    "cosine_similarity", "jaccard_similarity", "text_similarity",
    "extract_keywords", "textrank_keywords",
    "sentiment_score", "extractive_summary",
    "detect_language", "word_frequency", "vocabulary_richness",
]
