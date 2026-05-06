"""
HaLa Text Processing - Preprocessing

Provides text tokenization, normalization, stopword removal, stemming,
lemmatization, n-gram generation, sequence padding, and vocabulary building.
All implementations from scratch using only numpy.
"""

from typing import List, Dict, Tuple, Set, Optional
import numpy as np
import re
import unicodedata
from collections import Counter


# ---------------------------------------------------------------------------
# Built-in English stop words
# ---------------------------------------------------------------------------
ENGLISH_STOP_WORDS: Set[str] = {
    'a', 'about', 'above', 'after', 'again', 'against', 'all', 'also', 'am',
    'an', 'and', 'any', 'are', 'aren', 'arent', 'as', 'at', 'be', 'because',
    'been', 'before', 'being', 'below', 'between', 'both', 'but', 'by', 'can',
    'could', 'couldn', 'couldnt', 'd', 'dare', 'did', 'didn', 'didnt', 'do',
    'does', 'doesn', 'doesnt', 'doing', 'don', 'dont', 'down', 'during',
    'each', 'every', 'few', 'for', 'from', 'further', 'had', 'hadn', 'hadnt',
    'has', 'hasn', 'hasnt', 'have', 'haven', 'havent', 'having', 'he', 'her',
    'here', 'hers', 'herself', 'him', 'himself', 'his', 'how', 'i', 'if',
    'in', 'into', 'is', 'isn', 'isnt', 'it', 'its', 'itself', 'just', 'll',
    'm', 'may', 'me', 'might', 'mine', 'more', 'most', 'must', 'mustn',
    'mustnt', 'my', 'myself', 'need', 'no', 'nor', 'not', 'now', 'o', 'of',
    'off', 'on', 'once', 'only', 'or', 'other', 'ought', 'our', 'ours',
    'ourselves', 'out', 'over', 'own', 're', 's', 'same', 'shall', 'shan',
    'shant', 'she', 'should', 'shouldn', 'shouldnt', 'so', 'some', 'such',
    't', 'than', 'that', 'the', 'their', 'theirs', 'them', 'themselves',
    'then', 'there', 'these', 'they', 'this', 'those', 'through', 'to',
    'too', 'under', 'until', 'up', 'us', 'used', 've', 'very', 'was',
    'wasn', 'wasnt', 'we', 'were', 'weren', 'werent', 'what', 'when',
    'where', 'which', 'while', 'who', 'whom', 'whose', 'why', 'will',
    'with', 'won', 'wont', 'would', 'wouldn', 'wouldnt', 'y', 'you',
    'your', 'yours', 'yourself', 'yourselves',
}


# ===================================================================
# tokenize
# ===================================================================

def tokenize(text: str, method: str = 'word') -> List[str]:
    """
    Tokenize *text* into a list of tokens.

    Parameters
    ----------
    text : str
        Input text.
    method : str
        ``'word'``  - split on word boundaries (default).
        ``'sentence'`` - split into sentences.
        ``'character'`` - split into individual characters.

    Returns
    -------
    list[str]
    """
    if method == 'word':
        return re.findall(r'\b\w+\b', text)
    elif method == 'sentence':
        # Split on sentence-ending punctuation, keep non-empty parts
        parts = re.split(r'(?<=[.!?])\s+', text)
        return [s.strip() for s in parts if s.strip()]
    elif method == 'character':
        return list(text)
    else:
        raise ValueError(f"Unknown tokenization method: {method}")


# ===================================================================
# remove_stopwords
# ===================================================================

def remove_stopwords(tokens: List[str], language: str = 'english') -> List[str]:
    """
    Remove stop words from *tokens*.

    Parameters
    ----------
    tokens : list[str]
    language : str
        Currently only ``'english'`` is supported (built-in list).

    Returns
    -------
    list[str]
    """
    if language == 'english':
        sw = ENGLISH_STOP_WORDS
    else:
        sw = ENGLISH_STOP_WORDS  # fallback
    return [t for t in tokens if t.lower() not in sw]


# ===================================================================
# Porter Stemmer (from scratch)
# ===================================================================

def _measure(stem_part: str) -> int:
    """Return the *measure* m of a stem (number of VC sequences)."""
    # Classify each character as vowel (v) or consonant (c)
    vowels = set('aeiou')
    cv = []
    for i, ch in enumerate(stem_part):
        if ch in vowels:
            cv.append('v')
        elif ch == 'y' and i == 0:
            cv.append('c')
        elif ch == 'y' and i > 0 and stem_part[i - 1] not in vowels:
            cv.append('v')
        else:
            cv.append('c')
    # Collapse consecutive identical labels
    pattern = ''.join(cv)
    # Count VC pairs
    m = 0
    i = 0
    n = len(pattern)
    while i < n and pattern[i] == 'c':
        i += 1
    while i < n:
        if pattern[i] == 'v':
            while i < n and pattern[i] == 'v':
                i += 1
            if i < n:
                while i < n and pattern[i] == 'c':
                    i += 1
                m += 1
    return m


def _has_vowel(stem_part: str) -> bool:
    vowels = set('aeiou')
    for i, ch in enumerate(stem_part):
        if ch in vowels:
            return True
        if ch == 'y' and i > 0 and stem_part[i - 1] not in vowels:
            return True
    return False


def _ends_double_consonant(word: str) -> bool:
    if len(word) < 2:
        return False
    return word[-1] == word[-2] and word[-1] not in 'aeiou'


def _cvc(word: str) -> bool:
    """Check if word ends consonant-vowel-consonant (and last c is not w, x, y)."""
    if len(word) < 3:
        return False
    vowels = set('aeiou')
    c3 = word[-1] not in vowels and word[-1] not in 'wxy'
    c2 = word[-2] in vowels or (word[-2] == 'y' and len(word) >= 3 and word[-3] not in vowels)
    c1 = word[-3] not in vowels
    return c1 and c2 and c3


def stem(word: str, method: str = 'porter') -> str:
    """
    Stem a single word using the Porter stemming algorithm.

    Parameters
    ----------
    word : str
    method : str
        Only ``'porter'`` is supported.

    Returns
    -------
    str
    """
    if method != 'porter':
        raise ValueError(f"Unknown stemming method: {method}")
    return _porter_stem(word)


def _porter_stem(word: str) -> str:
    """Full Porter Stemmer implementation (5 steps)."""
    word = word.lower().strip()
    if len(word) <= 2:
        return word

    # Step 1a
    if word.endswith('sses'):
        word = word[:-2]
    elif word.endswith('ies'):
        word = word[:-2]
    elif word.endswith('ss'):
        pass
    elif word.endswith('s'):
        word = word[:-1]

    # Step 1b
    step1b_extra = False
    if word.endswith('eed'):
        base = word[:-3]
        if _measure(base) > 0:
            word = word[:-1]
    elif word.endswith('ed'):
        base = word[:-2]
        if _has_vowel(base):
            word = base
            step1b_extra = True
    elif word.endswith('ing'):
        base = word[:-3]
        if _has_vowel(base):
            word = base
            step1b_extra = True

    if step1b_extra:
        if word.endswith('at') or word.endswith('bl') or word.endswith('iz'):
            word += 'e'
        elif _ends_double_consonant(word) and word[-1] not in 'lsz':
            word = word[:-1]
        elif _measure(word) == 1 and _cvc(word):
            word += 'e'

    # Step 1c
    if word.endswith('y') and _has_vowel(word[:-1]):
        word = word[:-1] + 'i'

    # Step 2
    step2_map = {
        'ational': 'ate', 'tional': 'tion', 'enci': 'ence', 'anci': 'ance',
        'izer': 'ize', 'abli': 'able', 'alli': 'al', 'entli': 'ent',
        'eli': 'e', 'ousli': 'ous', 'ization': 'ize', 'ation': 'ate',
        'ator': 'ate', 'alism': 'al', 'iveness': 'ive', 'fulness': 'ful',
        'ousness': 'ous', 'aliti': 'al', 'iviti': 'ive', 'biliti': 'ble',
    }
    for suffix, replacement in step2_map.items():
        if word.endswith(suffix):
            base = word[:-len(suffix)]
            if _measure(base) > 0:
                word = base + replacement
            break

    # Step 3
    step3_map = {
        'icate': 'ic', 'ative': '', 'alize': 'al',
        'iciti': 'ic', 'ical': 'ic', 'ful': '', 'ness': '',
    }
    for suffix, replacement in step3_map.items():
        if word.endswith(suffix):
            base = word[:-len(suffix)]
            if _measure(base) > 0:
                word = base + replacement
            break

    # Step 4
    step4_suffixes = [
        'al', 'ance', 'ence', 'er', 'ic', 'able', 'ible', 'ant',
        'ement', 'ment', 'ent', 'ion', 'ou', 'ism', 'ate', 'iti',
        'ous', 'ive', 'ize',
    ]
    for suffix in step4_suffixes:
        if word.endswith(suffix):
            base = word[:-len(suffix)]
            if _measure(base) > 1:
                if suffix == 'ion' and len(base) > 0 and base[-1] in 'st':
                    word = base
                elif suffix != 'ion':
                    word = base
            break

    # Step 5a
    if word.endswith('e'):
        base = word[:-1]
        m = _measure(base)
        if m > 1:
            word = base
        elif m == 1 and not _cvc(base):
            word = base

    # Step 5b
    if _measure(word) > 1 and _ends_double_consonant(word) and word[-1] == 'l':
        word = word[:-1]

    return word


# ===================================================================
# lemmatize (simple rule-based)
# ===================================================================

def lemmatize(word: str) -> str:
    """
    Simple rule-based lemmatization.

    Handles common English inflectional suffixes. Not a full morphological
    analyzer -- just a practical heuristic.

    Parameters
    ----------
    word : str

    Returns
    -------
    str
    """
    word = word.lower().strip()
    if len(word) <= 2:
        return word

    # Irregular forms (small built-in table)
    irregulars = {
        'are': 'be', 'is': 'be', 'was': 'be', 'were': 'be', 'been': 'be',
        'am': 'be', 'being': 'be',
        'has': 'have', 'had': 'have', 'having': 'have',
        'does': 'do', 'did': 'do', 'doing': 'do',
        'goes': 'go', 'went': 'go', 'gone': 'go', 'going': 'go',
        'ran': 'run', 'running': 'run',
        'better': 'good', 'best': 'good',
        'worse': 'bad', 'worst': 'bad',
        'mice': 'mouse', 'men': 'man', 'women': 'woman',
        'children': 'child', 'feet': 'foot', 'teeth': 'tooth',
        'geese': 'goose', 'oxen': 'ox', 'leaves': 'leaf',
        'lives': 'life', 'knives': 'knife', 'wolves': 'wolf',
        'halves': 'half', 'selves': 'self', 'shelves': 'shelf',
    }
    if word in irregulars:
        return irregulars[word]

    # Plural nouns
    if word.endswith('ies') and len(word) > 4:
        return word[:-3] + 'y'
    if word.endswith('ves') and len(word) > 4:
        return word[:-3] + 'f'
    if word.endswith('ses') or word.endswith('xes') or word.endswith('zes'):
        return word[:-2]
    if word.endswith('ches') or word.endswith('shes'):
        return word[:-2]
    if word.endswith('s') and not word.endswith('ss') and len(word) > 3:
        return word[:-1]

    # Past tense / gerund
    if word.endswith('ied') and len(word) > 4:
        return word[:-3] + 'y'
    if word.endswith('ed') and len(word) > 4:
        candidate = word[:-2]
        if candidate.endswith('at') or candidate.endswith('iz') or candidate.endswith('bl'):
            return candidate + 'e'
        if len(candidate) >= 2 and candidate[-1] == candidate[-2] and candidate[-1] not in 'lsz':
            return candidate[:-1]
        return candidate
    if word.endswith('ing') and len(word) > 5:
        candidate = word[:-3]
        if len(candidate) >= 2 and candidate[-1] == candidate[-2] and candidate[-1] not in 'lsz':
            return candidate[:-1]
        if _cvc(candidate):
            return candidate + 'e'
        return candidate

    return word


# ===================================================================
# Text cleaning helpers
# ===================================================================

def remove_punctuation(text: str) -> str:
    """Remove all punctuation characters from *text*."""
    return re.sub(r'[^\w\s]', '', text)


def remove_numbers(text: str) -> str:
    """Remove all digit sequences from *text*."""
    return re.sub(r'\d+', '', text)


def remove_urls(text: str) -> str:
    """Remove URLs (http/https/ftp) from *text*."""
    return re.sub(r'https?://\S+|ftp://\S+|www\.\S+', '', text)


def remove_html(text: str) -> str:
    """Strip HTML / XML tags from *text*."""
    return re.sub(r'<[^>]+>', '', text)


# ===================================================================
# normalize
# ===================================================================

def normalize(text: str) -> str:
    """
    Normalize text: lowercase, strip whitespace, normalize unicode (NFC).

    Parameters
    ----------
    text : str

    Returns
    -------
    str
    """
    text = unicodedata.normalize('NFC', text)
    text = text.lower()
    text = ' '.join(text.split())  # collapse whitespace
    return text


# ===================================================================
# ngrams
# ===================================================================

def ngrams(tokens: List[str], n: int) -> List[Tuple[str, ...]]:
    """
    Generate n-grams from a token list.

    Parameters
    ----------
    tokens : list[str]
    n : int

    Returns
    -------
    list[tuple[str, ...]]

    Examples
    --------
    >>> ngrams(['a', 'b', 'c', 'd'], 2)
    [('a', 'b'), ('b', 'c'), ('c', 'd')]
    """
    if n < 1 or n > len(tokens):
        return []
    return [tuple(tokens[i:i + n]) for i in range(len(tokens) - n + 1)]


# ===================================================================
# pad_sequence
# ===================================================================

def pad_sequence(sequences: List[List[int]], max_length: int,
                 padding: str = 'post', value: int = 0) -> np.ndarray:
    """
    Pad (or truncate) a list of integer sequences to *max_length*.

    Parameters
    ----------
    sequences : list[list[int]]
        Each element is a variable-length sequence.
    max_length : int
        Target length.
    padding : str
        ``'post'`` (default) pads at the end; ``'pre'`` pads at the start.
    value : int
        Padding value (default 0).

    Returns
    -------
    np.ndarray of shape ``(len(sequences), max_length)``
    """
    result = np.full((len(sequences), max_length), fill_value=value, dtype=np.int64)
    for i, seq in enumerate(sequences):
        trunc = seq[:max_length]
        length = len(trunc)
        if padding == 'post':
            result[i, :length] = trunc
        else:  # pre
            result[i, max_length - length:] = trunc
    return result


# ===================================================================
# build_vocabulary
# ===================================================================

def build_vocabulary(texts: List[str], max_vocab: Optional[int] = None,
                     min_freq: int = 1) -> Dict[str, int]:
    """
    Build a word-to-index mapping from a corpus.

    Parameters
    ----------
    texts : list[str]
        Raw text documents.
    max_vocab : int or None
        Maximum vocabulary size. ``None`` means unlimited.
    min_freq : int
        Minimum token frequency to be included.

    Returns
    -------
    dict[str, int]
        Mapping from word to integer index (0-based, ordered by frequency).
    """
    counter: Counter = Counter()
    for text in texts:
        tokens = tokenize(text, method='word')
        counter.update(tokens)

    # Filter by min_freq and sort by frequency descending
    words = [w for w, c in counter.most_common() if c >= min_freq]

    if max_vocab is not None:
        words = words[:max_vocab]

    return {w: idx for idx, w in enumerate(words)}
