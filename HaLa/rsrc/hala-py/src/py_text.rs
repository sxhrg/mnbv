use pyo3::prelude::*;
use std::collections::HashMap;

pub fn register(m: &Bound<'_, PyModule>) -> PyResult<()> {
    #[pyfn(m)]
    fn tokenize(text: &str) -> Vec<String> {
        text.split(|c: char| c.is_whitespace() || c == ',' || c == '.' || c == ';' || c == ':' || c == '!' || c == '?')
            .filter(|s| !s.is_empty())
            .map(|s| s.to_string())
            .collect()
    }

    #[pyfn(m)]
    fn ngrams(tokens: Vec<String>, n: usize) -> Vec<Vec<String>> {
        if tokens.len() < n { return Vec::new(); }
        (0..=tokens.len() - n).map(|i| tokens[i..i + n].to_vec()).collect()
    }

    #[pyfn(m)]
    fn edit_distance(a: &str, b: &str) -> usize {
        let a: Vec<char> = a.chars().collect();
        let b: Vec<char> = b.chars().collect();
        let m = a.len();
        let n = b.len();
        let mut dp = vec![vec![0usize; n + 1]; m + 1];
        for i in 0..=m { dp[i][0] = i; }
        for j in 0..=n { dp[0][j] = j; }
        for i in 1..=m {
            for j in 1..=n {
                let cost = if a[i - 1] == b[j - 1] { 0 } else { 1 };
                dp[i][j] = (dp[i - 1][j] + 1).min(dp[i][j - 1] + 1).min(dp[i - 1][j - 1] + cost);
            }
        }
        dp[m][n]
    }

    #[pyfn(m)]
    fn cosine_similarity(a: Vec<f64>, b: Vec<f64>) -> f64 {
        let dot: f64 = a.iter().zip(b.iter()).map(|(x, y)| x * y).sum();
        let na: f64 = a.iter().map(|x| x * x).sum::<f64>().sqrt();
        let nb: f64 = b.iter().map(|x| x * x).sum::<f64>().sqrt();
        if na < 1e-15 || nb < 1e-15 { return 0.0; }
        dot / (na * nb)
    }

    #[pyfn(m)]
    fn jaccard_similarity(a: Vec<String>, b: Vec<String>) -> f64 {
        let set_a: std::collections::HashSet<_> = a.into_iter().collect();
        let set_b: std::collections::HashSet<_> = b.into_iter().collect();
        let intersection = set_a.intersection(&set_b).count();
        let union = set_a.union(&set_b).count();
        if union == 0 { return 0.0; }
        intersection as f64 / union as f64
    }

    #[pyfn(m)]
    fn tfidf(documents: Vec<Vec<String>>) -> (Vec<Vec<f64>>, Vec<String>) {
        let mut vocab: HashMap<String, usize> = HashMap::new();
        let mut words = Vec::new();
        for doc in &documents {
            for word in doc {
                if !vocab.contains_key(word) {
                    vocab.insert(word.clone(), words.len());
                    words.push(word.clone());
                }
            }
        }
        let n_docs = documents.len() as f64;
        let n_vocab = words.len();

        // IDF
        let mut df = vec![0.0; n_vocab];
        for doc in &documents {
            let unique: std::collections::HashSet<_> = doc.iter().collect();
            for word in unique {
                if let Some(&idx) = vocab.get(word) {
                    df[idx] += 1.0;
                }
            }
        }
        let idf: Vec<f64> = df.iter().map(|&d| (n_docs / (1.0 + d)).ln() + 1.0).collect();

        // TF-IDF
        let mut matrix = Vec::new();
        for doc in &documents {
            let mut tf = vec![0.0; n_vocab];
            for word in doc {
                if let Some(&idx) = vocab.get(word) {
                    tf[idx] += 1.0;
                }
            }
            let doc_len = doc.len() as f64;
            let tfidf_row: Vec<f64> = tf.iter().zip(idf.iter()).map(|(&t, &i)| (t / doc_len.max(1.0)) * i).collect();
            matrix.push(tfidf_row);
        }
        (matrix, words)
    }

    #[pyfn(m)]
    fn word_frequency(tokens: Vec<String>) -> HashMap<String, usize> {
        let mut freq = HashMap::new();
        for token in tokens {
            *freq.entry(token).or_insert(0) += 1;
        }
        freq
    }

    #[pyfn(m)]
    fn lcs(a: &str, b: &str) -> String {
        let a: Vec<char> = a.chars().collect();
        let b: Vec<char> = b.chars().collect();
        let m = a.len();
        let n = b.len();
        let mut dp = vec![vec![0usize; n + 1]; m + 1];
        for i in 1..=m {
            for j in 1..=n {
                if a[i - 1] == b[j - 1] {
                    dp[i][j] = dp[i - 1][j - 1] + 1;
                } else {
                    dp[i][j] = dp[i - 1][j].max(dp[i][j - 1]);
                }
            }
        }
        let mut result = Vec::new();
        let (mut i, mut j) = (m, n);
        while i > 0 && j > 0 {
            if a[i - 1] == b[j - 1] {
                result.push(a[i - 1]);
                i -= 1;
                j -= 1;
            } else if dp[i - 1][j] > dp[i][j - 1] {
                i -= 1;
            } else {
                j -= 1;
            }
        }
        result.reverse();
        result.into_iter().collect()
    }

    Ok(())
}
