//! Advanced text processing module.
//!
//! Provides a simplified Porter stemmer, skip-gram Word2Vec, Naive Bayes
//! classifier, TF-IDF computation, and common text utilities.
//! Uses only the Rust standard library.

use std::collections::{HashMap, HashSet};

// ---------------------------------------------------------------------------
// 1. Porter Stemmer (simplified)
// ---------------------------------------------------------------------------

/// A simplified English stemmer based on the Porter algorithm.
pub struct PorterStemmer;

impl PorterStemmer {
    /// Create a new stemmer instance.
    pub fn new() -> Self {
        PorterStemmer
    }

    /// Returns true if `c` is an English vowel (a, e, i, o, u).
    fn is_vowel(c: char) -> bool {
        matches!(c, 'a' | 'e' | 'i' | 'o' | 'u')
    }

    /// Returns true when the slice contains at least one vowel.
    fn contains_vowel(s: &str) -> bool {
        s.chars().any(Self::is_vowel)
    }

    /// Step 1a: plural / simple past suffixes.
    ///   sses -> ss
    ///   ies  -> i
    ///   ss   -> ss  (no change)
    ///   s    -> (remove)
    pub fn step1a(&self, word: &str) -> String {
        if word.ends_with("sses") {
            return word[..word.len() - 2].to_string();
        }
        if word.ends_with("ies") {
            return word[..word.len() - 2].to_string();
        }
        if word.ends_with("ss") {
            return word.to_string();
        }
        if word.ends_with('s') {
            return word[..word.len() - 1].to_string();
        }
        word.to_string()
    }

    /// Step 1b: past-tense / gerund suffixes.
    ///   eed -> ee  (if stem has a vowel before the suffix)
    ///   ed  -> (remove if stem contains a vowel)
    ///   ing -> (remove if stem contains a vowel)
    pub fn step1b(&self, word: &str) -> String {
        if word.ends_with("eed") {
            let stem = &word[..word.len() - 3];
            if Self::contains_vowel(stem) {
                return format!("{}ee", stem);
            }
            return word.to_string();
        }
        if word.ends_with("ed") {
            let stem = &word[..word.len() - 2];
            if Self::contains_vowel(stem) {
                return stem.to_string();
            }
            return word.to_string();
        }
        if word.ends_with("ing") {
            let stem = &word[..word.len() - 3];
            if Self::contains_vowel(stem) {
                return stem.to_string();
            }
            return word.to_string();
        }
        word.to_string()
    }

    /// Apply all stemming steps and return the stem.
    pub fn stem(&self, word: &str) -> String {
        let w = word.to_lowercase();
        let w = self.step1a(&w);
        self.step1b(&w)
    }
}

// ---------------------------------------------------------------------------
// 2. Word2Vec (simplified skip-gram)
// ---------------------------------------------------------------------------

/// Vocabulary built from a text corpus.
pub struct Vocabulary {
    pub word_to_index: HashMap<String, usize>,
    pub index_to_word: Vec<String>,
    pub frequency: HashMap<String, usize>,
}

impl Vocabulary {
    /// Build a vocabulary from whitespace-delimited text.
    pub fn build_vocabulary(text: &str) -> Self {
        let mut frequency: HashMap<String, usize> = HashMap::new();
        for token in text.split_whitespace() {
            let t = token.to_lowercase();
            *frequency.entry(t).or_insert(0) += 1;
        }

        let mut index_to_word: Vec<String> = frequency.keys().cloned().collect();
        index_to_word.sort();

        let word_to_index: HashMap<String, usize> = index_to_word
            .iter()
            .enumerate()
            .map(|(i, w)| (w.clone(), i))
            .collect();

        Vocabulary {
            word_to_index,
            index_to_word,
            frequency,
        }
    }

    /// Size of the vocabulary.
    pub fn len(&self) -> usize {
        self.index_to_word.len()
    }

    /// Whether the vocabulary is empty.
    pub fn is_empty(&self) -> bool {
        self.index_to_word.is_empty()
    }
}

/// Generate (center_index, context_index) skip-gram pairs from `tokens`
/// using the given `window` size and vocabulary.
pub fn generate_skipgram_pairs(
    tokens: &[String],
    vocab: &Vocabulary,
    window: usize,
) -> Vec<(usize, usize)> {
    let mut pairs = Vec::new();
    let len = tokens.len();
    for (i, token) in tokens.iter().enumerate() {
        if let Some(&center_idx) = vocab.word_to_index.get(token) {
            let start = if i >= window { i - window } else { 0 };
            let end = if i + window < len { i + window } else { len - 1 };
            for j in start..=end {
                if j == i {
                    continue;
                }
                if let Some(&ctx_idx) = vocab.word_to_index.get(&tokens[j]) {
                    pairs.push((center_idx, ctx_idx));
                }
            }
        }
    }
    pairs
}

/// A simplified Word2Vec model (skip-gram with basic SGD).
pub struct Word2VecModel {
    /// Embedding matrix: vocab_size x dimension.
    pub embeddings: Vec<Vec<f64>>,
    /// Embedding dimension.
    pub dimension: usize,
    /// Vocabulary size.
    pub vocab_size: usize,
}

impl Word2VecModel {
    /// Create a new model with small deterministic initial weights.
    pub fn new(vocab_size: usize, dimension: usize) -> Self {
        let mut embeddings = Vec::with_capacity(vocab_size);
        for i in 0..vocab_size {
            let mut row = Vec::with_capacity(dimension);
            for j in 0..dimension {
                // Deterministic pseudo-random initialisation.
                let val = ((i * 7 + j * 13 + 3) % 100) as f64 / 100.0 - 0.5;
                row.push(val);
            }
            embeddings.push(row);
        }
        Word2VecModel {
            embeddings,
            dimension,
            vocab_size,
        }
    }

    /// Perform a single SGD training step for a (center, context) pair.
    ///
    /// Uses a simplified softmax gradient: pushes the center and context
    /// vectors closer together by `learning_rate`.
    pub fn train_step(&mut self, center: usize, context: usize, learning_rate: f64) {
        if center >= self.vocab_size || context >= self.vocab_size {
            return;
        }
        for d in 0..self.dimension {
            let diff = self.embeddings[context][d] - self.embeddings[center][d];
            let grad = diff * learning_rate;
            self.embeddings[center][d] += grad;
            self.embeddings[context][d] -= grad * 0.5;
        }
    }

    /// Cosine similarity between two word vectors identified by index.
    pub fn cosine_similarity(&self, a: usize, b: usize) -> f64 {
        if a >= self.vocab_size || b >= self.vocab_size {
            return 0.0;
        }
        let va = &self.embeddings[a];
        let vb = &self.embeddings[b];
        let dot: f64 = va.iter().zip(vb.iter()).map(|(x, y)| x * y).sum();
        let mag_a: f64 = va.iter().map(|x| x * x).sum::<f64>().sqrt();
        let mag_b: f64 = vb.iter().map(|x| x * x).sum::<f64>().sqrt();
        if mag_a == 0.0 || mag_b == 0.0 {
            return 0.0;
        }
        dot / (mag_a * mag_b)
    }
}

// ---------------------------------------------------------------------------
// 3. Naive Bayes text classifier
// ---------------------------------------------------------------------------

/// A multinomial Naive Bayes classifier for text.
pub struct NaiveBayesClassifier {
    /// word counts per class: class -> (word -> count)
    pub class_word_counts: HashMap<String, HashMap<String, usize>>,
    /// number of documents per class
    pub class_doc_counts: HashMap<String, usize>,
    /// global vocabulary
    pub vocabulary: HashSet<String>,
}

impl NaiveBayesClassifier {
    /// Create an empty classifier.
    pub fn new() -> Self {
        NaiveBayesClassifier {
            class_word_counts: HashMap::new(),
            class_doc_counts: HashMap::new(),
            vocabulary: HashSet::new(),
        }
    }

    /// Train the classifier from labelled documents.
    ///
    /// Each entry is `(text, label)`.
    pub fn train(&mut self, documents: Vec<(&str, &str)>) {
        for (text, label) in documents {
            *self.class_doc_counts.entry(label.to_string()).or_insert(0) += 1;
            let tokens = tokenize(text);
            let word_counts = self
                .class_word_counts
                .entry(label.to_string())
                .or_insert_with(HashMap::new);
            for token in tokens {
                self.vocabulary.insert(token.clone());
                *word_counts.entry(token).or_insert(0) += 1;
            }
        }
    }

    /// Predict the class label for `text` using log-probabilities with
    /// Laplace (add-1) smoothing.
    pub fn predict(&self, text: &str) -> String {
        let tokens = tokenize(text);
        let total_docs: usize = self.class_doc_counts.values().sum();
        let vocab_size = self.vocabulary.len();

        let mut best_label = String::new();
        let mut best_score = f64::NEG_INFINITY;

        for (label, &doc_count) in &self.class_doc_counts {
            // Prior: log P(class)
            let mut score = (doc_count as f64 / total_docs as f64).ln();

            let word_counts = self.class_word_counts.get(label);
            let total_words_in_class: usize =
                word_counts.map_or(0, |wc| wc.values().sum());

            for token in &tokens {
                let count = word_counts
                    .and_then(|wc| wc.get(token))
                    .copied()
                    .unwrap_or(0);
                // Laplace smoothing
                let prob =
                    (count as f64 + 1.0) / (total_words_in_class as f64 + vocab_size as f64);
                score += prob.ln();
            }

            if score > best_score {
                best_score = score;
                best_label = label.clone();
            }
        }

        best_label
    }

    /// Compute classification accuracy on a test set.
    pub fn score(&self, test_set: Vec<(&str, &str)>) -> f64 {
        if test_set.is_empty() {
            return 0.0;
        }
        let correct = test_set
            .iter()
            .filter(|(text, label)| self.predict(text) == *label)
            .count();
        correct as f64 / test_set.len() as f64
    }
}

// ---------------------------------------------------------------------------
// 4. TF-IDF
// ---------------------------------------------------------------------------

/// Compute term frequency for a single document (token list).
pub fn compute_tf(tokens: &[String]) -> HashMap<String, f64> {
    let mut counts: HashMap<String, usize> = HashMap::new();
    for t in tokens {
        *counts.entry(t.clone()).or_insert(0) += 1;
    }
    let len = tokens.len() as f64;
    counts
        .into_iter()
        .map(|(word, count)| (word, count as f64 / len))
        .collect()
}

/// Compute inverse document frequency across a corpus.
///
/// `corpus` is a slice of token-lists (one per document).
pub fn compute_idf(corpus: &[Vec<String>]) -> HashMap<String, f64> {
    let n = corpus.len() as f64;
    let mut doc_freq: HashMap<String, usize> = HashMap::new();
    for doc in corpus {
        let unique: HashSet<&String> = doc.iter().collect();
        for word in unique {
            *doc_freq.entry(word.clone()).or_insert(0) += 1;
        }
    }
    doc_freq
        .into_iter()
        .map(|(word, df)| (word, (n / df as f64).ln()))
        .collect()
}

/// Compute the TF-IDF matrix for a corpus.
///
/// Returns one `HashMap<String, f64>` per document.
pub fn compute_tfidf(corpus: &[Vec<String>]) -> Vec<HashMap<String, f64>> {
    let idf = compute_idf(corpus);
    corpus
        .iter()
        .map(|doc| {
            let tf = compute_tf(doc);
            tf.into_iter()
                .map(|(word, tf_val)| {
                    let idf_val = idf.get(&word).copied().unwrap_or(0.0);
                    (word, tf_val * idf_val)
                })
                .collect()
        })
        .collect()
}

// ---------------------------------------------------------------------------
// 5. Text utilities
// ---------------------------------------------------------------------------

/// Tokenize text: lowercase, remove non-alphanumeric characters, split on
/// whitespace.
pub fn tokenize(text: &str) -> Vec<String> {
    let cleaned: String = text
        .chars()
        .map(|c| if c.is_alphanumeric() || c.is_whitespace() { c } else { ' ' })
        .collect();
    cleaned
        .split_whitespace()
        .map(|s| s.to_lowercase())
        .collect()
}

/// Generate n-grams from a token list.
pub fn ngrams(tokens: &[String], n: usize) -> Vec<Vec<String>> {
    if n == 0 || tokens.len() < n {
        return Vec::new();
    }
    tokens.windows(n).map(|w| w.to_vec()).collect()
}

/// Compute the Levenshtein edit distance between two strings.
pub fn edit_distance(a: &str, b: &str) -> usize {
    let a_chars: Vec<char> = a.chars().collect();
    let b_chars: Vec<char> = b.chars().collect();
    let m = a_chars.len();
    let n = b_chars.len();

    let mut dp = vec![vec![0usize; n + 1]; m + 1];

    for i in 0..=m {
        dp[i][0] = i;
    }
    for j in 0..=n {
        dp[0][j] = j;
    }

    for i in 1..=m {
        for j in 1..=n {
            let cost = if a_chars[i - 1] == b_chars[j - 1] { 0 } else { 1 };
            dp[i][j] = (dp[i - 1][j] + 1)
                .min(dp[i][j - 1] + 1)
                .min(dp[i - 1][j - 1] + cost);
        }
    }

    dp[m][n]
}

/// Jaccard similarity between two token sets.
pub fn jaccard_similarity(a: &[String], b: &[String]) -> f64 {
    let set_a: HashSet<&String> = a.iter().collect();
    let set_b: HashSet<&String> = b.iter().collect();
    let intersection = set_a.intersection(&set_b).count();
    let union = set_a.union(&set_b).count();
    if union == 0 {
        return 0.0;
    }
    intersection as f64 / union as f64
}

// ---------------------------------------------------------------------------
// Tests
// ---------------------------------------------------------------------------

#[cfg(test)]
mod tests {
    use super::*;

    // -- Porter Stemmer tests -----------------------------------------------

    #[test]
    fn test_step1a_sses() {
        let s = PorterStemmer::new();
        assert_eq!(s.step1a("caresses"), "caress");
    }

    #[test]
    fn test_step1a_ies() {
        let s = PorterStemmer::new();
        assert_eq!(s.step1a("ponies"), "poni");
    }

    #[test]
    fn test_step1a_ss() {
        let s = PorterStemmer::new();
        assert_eq!(s.step1a("caress"), "caress");
    }

    #[test]
    fn test_step1a_s() {
        let s = PorterStemmer::new();
        assert_eq!(s.step1a("cats"), "cat");
    }

    #[test]
    fn test_step1b_eed_with_vowel() {
        let s = PorterStemmer::new();
        assert_eq!(s.step1b("agreed"), "agree");
    }

    #[test]
    fn test_step1b_eed_no_vowel() {
        let s = PorterStemmer::new();
        // "f" has no vowel, so "feed" stays unchanged.
        assert_eq!(s.step1b("feed"), "feed");
    }

    #[test]
    fn test_step1b_ed() {
        let s = PorterStemmer::new();
        assert_eq!(s.step1b("plastered"), "plaster");
    }

    #[test]
    fn test_step1b_ing() {
        let s = PorterStemmer::new();
        assert_eq!(s.step1b("motoring"), "motor");
    }

    #[test]
    fn test_stem_combined() {
        let s = PorterStemmer::new();
        assert_eq!(s.stem("caresses"), "caress");
        assert_eq!(s.stem("ponies"), "poni");
        assert_eq!(s.stem("cats"), "cat");
        assert_eq!(s.stem("agreed"), "agree");
    }

    // -- Vocabulary / skip-gram tests ---------------------------------------

    #[test]
    fn test_build_vocabulary() {
        let vocab = Vocabulary::build_vocabulary("the cat sat on the mat");
        assert_eq!(vocab.len(), 5); // the, cat, sat, on, mat
        assert_eq!(vocab.frequency.get("the"), Some(&2));
        assert_eq!(vocab.frequency.get("cat"), Some(&1));
        assert!(vocab.word_to_index.contains_key("mat"));
    }

    #[test]
    fn test_vocabulary_empty() {
        let vocab = Vocabulary::build_vocabulary("");
        assert!(vocab.is_empty());
    }

    #[test]
    fn test_generate_skipgram_pairs() {
        let text = "a b c d";
        let vocab = Vocabulary::build_vocabulary(text);
        let tokens: Vec<String> = text.split_whitespace().map(|s| s.to_string()).collect();
        let pairs = generate_skipgram_pairs(&tokens, &vocab, 1);
        // window=1: each word pairs with its immediate neighbours.
        assert!(!pairs.is_empty());
        // "a"->"b", "b"->"a", "b"->"c", "c"->"b", "c"->"d", "d"->"c" = 6
        assert_eq!(pairs.len(), 6);
    }

    // -- Word2Vec model tests -----------------------------------------------

    #[test]
    fn test_word2vec_creation() {
        let model = Word2VecModel::new(10, 5);
        assert_eq!(model.vocab_size, 10);
        assert_eq!(model.dimension, 5);
        assert_eq!(model.embeddings.len(), 10);
        assert_eq!(model.embeddings[0].len(), 5);
    }

    #[test]
    fn test_cosine_similarity_identical() {
        let model = Word2VecModel::new(5, 3);
        let sim = model.cosine_similarity(0, 0);
        assert!((sim - 1.0).abs() < 1e-9, "Self-similarity should be 1.0");
    }

    #[test]
    fn test_train_step_moves_vectors() {
        let mut model = Word2VecModel::new(5, 3);
        let before = model.cosine_similarity(0, 1);
        for _ in 0..50 {
            model.train_step(0, 1, 0.1);
        }
        let after = model.cosine_similarity(0, 1);
        // After training, vectors for 0 and 1 should be more similar.
        assert!(
            after >= before,
            "Cosine similarity should increase after training: before={before}, after={after}"
        );
    }

    #[test]
    fn test_cosine_similarity_out_of_bounds() {
        let model = Word2VecModel::new(3, 2);
        assert_eq!(model.cosine_similarity(0, 100), 0.0);
    }

    // -- Naive Bayes tests --------------------------------------------------

    #[test]
    fn test_naive_bayes_train_and_predict() {
        let mut clf = NaiveBayesClassifier::new();
        clf.train(vec![
            ("I love this movie it is great", "positive"),
            ("wonderful film amazing acting", "positive"),
            ("this movie is terrible bad", "negative"),
            ("awful film horrible acting", "negative"),
        ]);

        assert_eq!(clf.predict("great movie love it"), "positive");
        assert_eq!(clf.predict("terrible awful horrible"), "negative");
    }

    #[test]
    fn test_naive_bayes_score() {
        let mut clf = NaiveBayesClassifier::new();
        clf.train(vec![
            ("good great excellent", "positive"),
            ("wonderful amazing fantastic", "positive"),
            ("bad terrible awful", "negative"),
            ("horrible dreadful poor", "negative"),
        ]);

        let accuracy = clf.score(vec![
            ("good wonderful", "positive"),
            ("terrible horrible", "negative"),
        ]);
        assert!(
            accuracy >= 0.5,
            "Accuracy should be reasonable: {accuracy}"
        );
    }

    #[test]
    fn test_naive_bayes_empty_test_set() {
        let clf = NaiveBayesClassifier::new();
        assert_eq!(clf.score(vec![]), 0.0);
    }

    // -- TF-IDF tests -------------------------------------------------------

    #[test]
    fn test_compute_tf() {
        let tokens: Vec<String> = vec!["a", "b", "a", "c"]
            .into_iter()
            .map(String::from)
            .collect();
        let tf = compute_tf(&tokens);
        assert!((tf["a"] - 0.5).abs() < 1e-9);
        assert!((tf["b"] - 0.25).abs() < 1e-9);
        assert!((tf["c"] - 0.25).abs() < 1e-9);
    }

    #[test]
    fn test_compute_idf() {
        let corpus: Vec<Vec<String>> = vec![
            vec!["a", "b"].into_iter().map(String::from).collect(),
            vec!["a", "c"].into_iter().map(String::from).collect(),
        ];
        let idf = compute_idf(&corpus);
        // "a" appears in both docs -> ln(2/2) = 0
        assert!((idf["a"] - 0.0).abs() < 1e-9);
        // "b" appears in 1 doc -> ln(2/1) = ln(2)
        assert!((idf["b"] - 2.0_f64.ln()).abs() < 1e-9);
    }

    #[test]
    fn test_compute_tfidf() {
        let corpus: Vec<Vec<String>> = vec![
            vec!["a", "b"].into_iter().map(String::from).collect(),
            vec!["a", "c"].into_iter().map(String::from).collect(),
        ];
        let tfidf = compute_tfidf(&corpus);
        assert_eq!(tfidf.len(), 2);
        // "a" has idf=0, so tfidf=0 in both docs.
        assert!((tfidf[0]["a"] - 0.0).abs() < 1e-9);
        // "b" has tf=0.5, idf=ln(2), so tfidf = 0.5 * ln(2)
        let expected = 0.5 * 2.0_f64.ln();
        assert!((tfidf[0]["b"] - expected).abs() < 1e-9);
    }

    // -- Text utility tests -------------------------------------------------

    #[test]
    fn test_tokenize_basic() {
        let tokens = tokenize("Hello, World! This is a test.");
        assert_eq!(tokens, vec!["hello", "world", "this", "is", "a", "test"]);
    }

    #[test]
    fn test_tokenize_empty() {
        let tokens = tokenize("");
        assert!(tokens.is_empty());
    }

    #[test]
    fn test_ngrams_bigrams() {
        let tokens: Vec<String> = vec!["a", "b", "c", "d"]
            .into_iter()
            .map(String::from)
            .collect();
        let bg = ngrams(&tokens, 2);
        assert_eq!(bg.len(), 3);
        assert_eq!(bg[0], vec!["a", "b"]);
        assert_eq!(bg[2], vec!["c", "d"]);
    }

    #[test]
    fn test_ngrams_trigrams() {
        let tokens: Vec<String> = vec!["a", "b", "c", "d"]
            .into_iter()
            .map(String::from)
            .collect();
        let tg = ngrams(&tokens, 3);
        assert_eq!(tg.len(), 2);
        assert_eq!(tg[0], vec!["a", "b", "c"]);
    }

    #[test]
    fn test_ngrams_too_large() {
        let tokens: Vec<String> = vec!["a"].into_iter().map(String::from).collect();
        assert!(ngrams(&tokens, 3).is_empty());
    }

    #[test]
    fn test_ngrams_zero() {
        let tokens: Vec<String> = vec!["a", "b"].into_iter().map(String::from).collect();
        assert!(ngrams(&tokens, 0).is_empty());
    }

    #[test]
    fn test_edit_distance_identical() {
        assert_eq!(edit_distance("kitten", "kitten"), 0);
    }

    #[test]
    fn test_edit_distance_classic() {
        assert_eq!(edit_distance("kitten", "sitting"), 3);
    }

    #[test]
    fn test_edit_distance_empty() {
        assert_eq!(edit_distance("", "abc"), 3);
        assert_eq!(edit_distance("abc", ""), 3);
        assert_eq!(edit_distance("", ""), 0);
    }

    #[test]
    fn test_jaccard_similarity_identical() {
        let a: Vec<String> = vec!["a", "b", "c"].into_iter().map(String::from).collect();
        let sim = jaccard_similarity(&a, &a);
        assert!((sim - 1.0).abs() < 1e-9);
    }

    #[test]
    fn test_jaccard_similarity_disjoint() {
        let a: Vec<String> = vec!["a", "b"].into_iter().map(String::from).collect();
        let b: Vec<String> = vec!["c", "d"].into_iter().map(String::from).collect();
        assert!((jaccard_similarity(&a, &b) - 0.0).abs() < 1e-9);
    }

    #[test]
    fn test_jaccard_similarity_partial() {
        let a: Vec<String> = vec!["a", "b", "c"].into_iter().map(String::from).collect();
        let b: Vec<String> = vec!["b", "c", "d"].into_iter().map(String::from).collect();
        // intersection = {b, c} = 2, union = {a, b, c, d} = 4 -> 0.5
        assert!((jaccard_similarity(&a, &b) - 0.5).abs() < 1e-9);
    }

    #[test]
    fn test_jaccard_similarity_empty() {
        let a: Vec<String> = Vec::new();
        let b: Vec<String> = Vec::new();
        assert_eq!(jaccard_similarity(&a, &b), 0.0);
    }
}
