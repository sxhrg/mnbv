"""
HaLa Text Processing - Vectorization

Provides CountVectorizer, TfidfVectorizer, Word2Vec (Skip-gram with negative
sampling), HashingVectorizer, and BM25. All implementations from scratch
using only numpy.
"""

from typing import List, Dict, Tuple, Optional
import numpy as np
from collections import Counter
import re
import hashlib


# ===================================================================
# Helper: simple word tokenizer (avoids circular import)
# ===================================================================

def _tokenize(text: str) -> List[str]:
    """Basic word tokenizer."""
    return re.findall(r'\b\w+\b', text.lower())


# ===================================================================
# CountVectorizer
# ===================================================================

class CountVectorizer:
    """
    Bag-of-words representation.

    Converts a collection of text documents to a matrix of token counts.

    Examples
    --------
    >>> cv = CountVectorizer()
    >>> X = cv.fit_transform(["hello world", "hello python world"])
    >>> cv.vocabulary_
    {'hello': 0, 'world': 1, 'python': 2}
    """

    def __init__(self, max_features: Optional[int] = None,
                 min_df: int = 1, max_df: float = 1.0):
        self.max_features = max_features
        self.min_df = min_df
        self.max_df = max_df
        self.vocabulary_: Dict[str, int] = {}

    def fit(self, texts: List[str]) -> 'CountVectorizer':
        """Learn vocabulary from *texts*."""
        n_docs = len(texts)
        word_freq: Counter = Counter()
        doc_freq: Counter = Counter()

        for text in texts:
            tokens = _tokenize(text)
            word_freq.update(tokens)
            doc_freq.update(set(tokens))

        # Filter by document frequency
        valid = []
        for word, _ in word_freq.most_common():
            df_ratio = doc_freq[word] / n_docs
            if doc_freq[word] >= self.min_df and df_ratio <= self.max_df:
                valid.append(word)

        if self.max_features is not None:
            valid = valid[:self.max_features]

        self.vocabulary_ = {w: i for i, w in enumerate(valid)}
        return self

    def transform(self, texts: List[str]) -> np.ndarray:
        """Transform *texts* into a count matrix."""
        X = np.zeros((len(texts), len(self.vocabulary_)), dtype=np.float64)
        for i, text in enumerate(texts):
            tokens = _tokenize(text)
            for tok in tokens:
                if tok in self.vocabulary_:
                    X[i, self.vocabulary_[tok]] += 1
        return X

    def fit_transform(self, texts: List[str]) -> np.ndarray:
        """Fit and transform in one step."""
        self.fit(texts)
        return self.transform(texts)

    def get_feature_names(self) -> List[str]:
        """Return ordered feature (word) names."""
        inv = [''] * len(self.vocabulary_)
        for w, idx in self.vocabulary_.items():
            inv[idx] = w
        return inv


# ===================================================================
# TfidfVectorizer
# ===================================================================

class TfidfVectorizer:
    """
    TF-IDF representation.

    Supports three TF schemes (raw, log, boolean) and IDF with smoothing.

    Examples
    --------
    >>> tv = TfidfVectorizer()
    >>> X = tv.fit_transform(["the cat sat", "the cat played"])
    """

    def __init__(self, max_features: Optional[int] = None,
                 min_df: int = 1, max_df: float = 1.0,
                 tf_method: str = 'raw', smooth_idf: bool = True,
                 norm: str = 'l2'):
        """
        Parameters
        ----------
        tf_method : str
            ``'raw'`` (default), ``'log'``, or ``'boolean'``.
        smooth_idf : bool
            Add 1 to document frequencies to prevent zero division.
        norm : str
            ``'l2'``, ``'l1'``, or ``None``.
        """
        self.tf_method = tf_method
        self.smooth_idf = smooth_idf
        self.norm = norm
        self._cv = CountVectorizer(max_features=max_features,
                                   min_df=min_df, max_df=max_df)
        self.idf_: Optional[np.ndarray] = None

    def fit(self, texts: List[str]) -> 'TfidfVectorizer':
        """Learn vocabulary and IDF weights."""
        X_count = self._cv.fit_transform(texts)
        n_docs = len(texts)
        df = np.sum(X_count > 0, axis=0)

        if self.smooth_idf:
            self.idf_ = np.log((n_docs + 1) / (df + 1)) + 1.0
        else:
            self.idf_ = np.log(n_docs / (df + 1e-12)) + 1.0
        return self

    def transform(self, texts: List[str]) -> np.ndarray:
        """Transform *texts* into a TF-IDF matrix."""
        X_count = self._cv.transform(texts)

        # TF
        if self.tf_method == 'raw':
            tf = X_count
        elif self.tf_method == 'log':
            tf = np.log1p(X_count)
        elif self.tf_method == 'boolean':
            tf = (X_count > 0).astype(np.float64)
        else:
            tf = X_count

        # TF-IDF
        tfidf = tf * self.idf_

        # Normalize rows
        if self.norm == 'l2':
            row_norms = np.linalg.norm(tfidf, axis=1, keepdims=True)
            row_norms[row_norms == 0] = 1.0
            tfidf = tfidf / row_norms
        elif self.norm == 'l1':
            row_norms = np.sum(np.abs(tfidf), axis=1, keepdims=True)
            row_norms[row_norms == 0] = 1.0
            tfidf = tfidf / row_norms

        return tfidf

    def fit_transform(self, texts: List[str]) -> np.ndarray:
        self.fit(texts)
        return self.transform(texts)

    @property
    def vocabulary_(self) -> Dict[str, int]:
        return self._cv.vocabulary_

    def get_feature_names(self) -> List[str]:
        return self._cv.get_feature_names()


# ===================================================================
# Word2Vec  (Skip-gram with negative sampling)
# ===================================================================

class Word2Vec:
    """
    Simplified Word2Vec using Skip-gram with negative sampling.

    Examples
    --------
    >>> sentences = [["the", "cat", "sat"], ["the", "dog", "ran"]]
    >>> w2v = Word2Vec(vector_size=50, window=2, negative=5)
    >>> w2v.train(sentences, epochs=10)
    >>> w2v.most_similar("cat", topn=3)
    """

    def __init__(self, vector_size: int = 100, window: int = 5,
                 min_count: int = 1, negative: int = 5,
                 learning_rate: float = 0.025):
        self.vector_size = vector_size
        self.window = window
        self.min_count = min_count
        self.negative = negative
        self.lr = learning_rate

        self.vocab_: Dict[str, int] = {}
        self._idx2word: Dict[int, str] = {}
        self._W: Optional[np.ndarray] = None   # input (target) embeddings
        self._C: Optional[np.ndarray] = None   # context embeddings
        self._counts: Optional[np.ndarray] = None
        self._noise_dist: Optional[np.ndarray] = None

    # ----- helpers -----

    def _build_vocab(self, sentences: List[List[str]]) -> None:
        freq: Counter = Counter()
        for sent in sentences:
            freq.update(sent)
        idx = 0
        for word, count in freq.most_common():
            if count >= self.min_count:
                self.vocab_[word] = idx
                self._idx2word[idx] = word
                idx += 1
        V = len(self.vocab_)
        self._counts = np.zeros(V, dtype=np.float64)
        for w, i in self.vocab_.items():
            self._counts[i] = freq[w]
        # Noise distribution: unigram^0.75
        powered = self._counts ** 0.75
        self._noise_dist = powered / powered.sum()

    def _sample_negatives(self, k: int) -> np.ndarray:
        """Sample *k* negative indices from the noise distribution."""
        return np.random.choice(len(self.vocab_), size=k, replace=True,
                                p=self._noise_dist)

    @staticmethod
    def _sigmoid(x: np.ndarray) -> np.ndarray:
        x = np.clip(x, -15, 15)
        return 1.0 / (1.0 + np.exp(-x))

    # ----- public API -----

    def train(self, sentences: List[List[str]], epochs: int = 5) -> 'Word2Vec':
        """
        Train embeddings on *sentences*.

        Parameters
        ----------
        sentences : list[list[str]]
            Pre-tokenized sentences.
        epochs : int
        """
        self._build_vocab(sentences)
        V = len(self.vocab_)
        if V == 0:
            return self

        rng = np.random.default_rng(42)
        self._W = (rng.random((V, self.vector_size)) - 0.5) / self.vector_size
        self._C = np.zeros((V, self.vector_size), dtype=np.float64)

        lr = self.lr
        total_words = sum(len(s) for s in sentences)

        for epoch in range(epochs):
            word_count = 0
            for sent in sentences:
                indices = [self.vocab_[w] for w in sent if w in self.vocab_]
                for pos, target_idx in enumerate(indices):
                    # Dynamic window
                    reduced = rng.integers(0, self.window) if self.window > 0 else 0
                    start = max(0, pos - self.window + reduced)
                    end = min(len(indices), pos + self.window - reduced + 1)

                    for ctx_pos in range(start, end):
                        if ctx_pos == pos:
                            continue
                        ctx_idx = indices[ctx_pos]

                        # Positive sample
                        w_vec = self._W[target_idx]
                        c_vec = self._C[ctx_idx]
                        score = self._sigmoid(np.dot(w_vec, c_vec))
                        grad = (score - 1.0) * lr
                        grad_w = grad * c_vec
                        grad_c = grad * w_vec
                        self._W[target_idx] -= grad_w
                        self._C[ctx_idx] -= grad_c

                        # Negative samples
                        neg_indices = self._sample_negatives(self.negative)
                        for neg_idx in neg_indices:
                            if neg_idx == ctx_idx:
                                continue
                            c_neg = self._C[neg_idx]
                            score_neg = self._sigmoid(np.dot(w_vec, c_neg))
                            grad_neg = score_neg * lr
                            self._W[target_idx] -= grad_neg * c_neg
                            self._C[neg_idx] -= grad_neg * w_vec

                    word_count += 1

            # Linear learning-rate decay
            lr = self.lr * max(1e-4, 1.0 - (epoch + 1) / epochs)

        return self

    def get_vector(self, word: str) -> np.ndarray:
        """Return the embedding vector for *word*."""
        if word not in self.vocab_:
            raise KeyError(f"'{word}' not in vocabulary")
        return self._W[self.vocab_[word]].copy()

    def most_similar(self, word: str, topn: int = 10) -> List[Tuple[str, float]]:
        """
        Find the *topn* most similar words by cosine similarity.

        Returns
        -------
        list[(str, float)]
        """
        if word not in self.vocab_:
            return []
        vec = self.get_vector(word)
        vec_norm = np.linalg.norm(vec)
        if vec_norm == 0:
            return []
        vec = vec / vec_norm

        # Compute cosine similarity against all words
        norms = np.linalg.norm(self._W, axis=1, keepdims=True)
        norms[norms == 0] = 1.0
        normed = self._W / norms
        sims = normed @ vec

        # Exclude the query word itself
        target_idx = self.vocab_[word]
        sims[target_idx] = -np.inf

        top_ids = np.argsort(sims)[::-1][:topn]
        return [(self._idx2word[int(i)], float(sims[i])) for i in top_ids]


# ===================================================================
# HashingVectorizer
# ===================================================================

class HashingVectorizer:
    """
    Feature hashing (hashing trick) vectorizer.

    Maps tokens to a fixed-size feature vector using a hash function.
    No vocabulary is stored, so this works for streaming / large-scale data.

    Examples
    --------
    >>> hv = HashingVectorizer(n_features=256)
    >>> X = hv.transform(["hello world", "foo bar"])
    """

    def __init__(self, n_features: int = 2**16, norm: str = 'l2'):
        self.n_features = n_features
        self.norm = norm

    @staticmethod
    def _hash_token(token: str) -> int:
        return int(hashlib.md5(token.encode('utf-8')).hexdigest(), 16)

    def transform(self, texts: List[str]) -> np.ndarray:
        """Transform *texts* into a hashed feature matrix."""
        X = np.zeros((len(texts), self.n_features), dtype=np.float64)
        for i, text in enumerate(texts):
            tokens = _tokenize(text)
            for tok in tokens:
                h = self._hash_token(tok)
                col = h % self.n_features
                sign = 1 if (h // self.n_features) % 2 == 0 else -1
                X[i, col] += sign

        if self.norm == 'l2':
            norms = np.linalg.norm(X, axis=1, keepdims=True)
            norms[norms == 0] = 1.0
            X = X / norms
        elif self.norm == 'l1':
            norms = np.sum(np.abs(X), axis=1, keepdims=True)
            norms[norms == 0] = 1.0
            X = X / norms

        return X

    def fit_transform(self, texts: List[str]) -> np.ndarray:
        """HashingVectorizer is stateless; this just calls transform."""
        return self.transform(texts)


# ===================================================================
# BM25
# ===================================================================

class BM25:
    """
    Okapi BM25 ranking function.

    Parameters
    ----------
    k1 : float
        Term frequency saturation parameter (default 1.5).
    b : float
        Length normalization parameter (default 0.75).

    Examples
    --------
    >>> bm25 = BM25()
    >>> bm25.fit(["the cat sat on the mat", "the dog played in the park"])
    >>> scores = bm25.score("cat park")
    """

    def __init__(self, k1: float = 1.5, b: float = 0.75):
        self.k1 = k1
        self.b = b
        self._doc_tokens: List[List[str]] = []
        self._doc_len: np.ndarray = np.array([])
        self._avgdl: float = 0.0
        self._n_docs: int = 0
        self._df: Dict[str, int] = {}
        self._idf: Dict[str, float] = {}

    def fit(self, texts: List[str]) -> 'BM25':
        """Index the corpus."""
        self._doc_tokens = [_tokenize(t) for t in texts]
        self._n_docs = len(texts)
        self._doc_len = np.array([len(d) for d in self._doc_tokens], dtype=np.float64)
        self._avgdl = float(self._doc_len.mean()) if self._n_docs > 0 else 1.0

        # Document frequency
        df: Counter = Counter()
        for tokens in self._doc_tokens:
            df.update(set(tokens))
        self._df = dict(df)

        # IDF (with smoothing to avoid negatives)
        self._idf = {}
        for term, freq in self._df.items():
            self._idf[term] = np.log((self._n_docs - freq + 0.5) / (freq + 0.5) + 1.0)

        return self

    def score(self, query: str) -> np.ndarray:
        """
        Score every document against *query*.

        Returns
        -------
        np.ndarray of shape ``(n_docs,)``
        """
        q_tokens = _tokenize(query)
        scores = np.zeros(self._n_docs, dtype=np.float64)

        for term in q_tokens:
            if term not in self._idf:
                continue
            idf_val = self._idf[term]
            for i, doc_tokens in enumerate(self._doc_tokens):
                tf = doc_tokens.count(term)
                dl = self._doc_len[i]
                numerator = tf * (self.k1 + 1)
                denominator = tf + self.k1 * (1 - self.b + self.b * dl / self._avgdl)
                scores[i] += idf_val * numerator / denominator

        return scores

    def top_k(self, query: str, k: int = 10) -> List[Tuple[int, float]]:
        """Return the top-*k* document indices and scores."""
        scores = self.score(query)
        top_ids = np.argsort(scores)[::-1][:k]
        return [(int(idx), float(scores[idx])) for idx in top_ids]
