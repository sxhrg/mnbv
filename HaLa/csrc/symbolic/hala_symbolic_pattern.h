/**
 * hala_symbolic_pattern.h - Pattern matching and rewriting for HaLa
 *
 * Pattern matching engine with wildcards, conditions, and rewrite rules.
 * Pure C API, C++ callable via extern "C".
 */
#pragma once
#ifndef HALA_SYMBOLIC_PATTERN_H
#define HALA_SYMBOLIC_PATTERN_H

#include "hala_symbolic_expr.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ═══════════════════════════════════════════════════════════════════
 * Pattern matching
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Match result containing variable bindings.
 */
typedef struct {
    bool         matched;           /* true if pattern matched              */
    const char** var_names;         /* Array of matched variable names      */
    HalaSymExpr** var_values;       /* Array of matched values              */
    uint32_t     var_count;         /* Number of bindings                   */
} HalaMatchResult;

/**
 * Match an expression against a pattern.
 *
 * Pattern syntax:
 *   - Literal values match exactly
 *   - Symbols starting with '_' are wildcards (e.g., _x, _a)
 *   - _  matches any single expression
 *   - __ matches zero or more expressions (sequence)
 *
 * Example: match(x+1, _a+1) → {matched: true, bindings: {_a: x}}
 *
 * @param ctx     Owning symbolic context; must not be NULL.
 * @param expr    Expression to match; must not be NULL.
 * @param pattern Pattern expression; must not be NULL.
 * @return        Match result (caller must free with hala_sym_match_result_free).
 */
HALA_EXPORT HalaMatchResult hala_sym_match(HalaSymContext* ctx,
                                            HalaSymExpr*    expr,
                                            HalaSymExpr*    pattern);

/**
 * Match with additional conditions.
 *
 * Conditions are predicates that must be satisfied by matched variables.
 *
 * @param ctx        Owning symbolic context; must not be NULL.
 * @param expr       Expression to match; must not be NULL.
 * @param pattern    Pattern expression; must not be NULL.
 * @param conditions Array of condition expressions; may be NULL.
 * @param cond_count Number of conditions.
 * @return           Match result (caller must free).
 */
HALA_EXPORT HalaMatchResult hala_sym_match_cond(HalaSymContext* ctx,
                                                 HalaSymExpr*    expr,
                                                 HalaSymExpr*    pattern,
                                                 HalaSymExpr**   conditions,
                                                 uint32_t        cond_count);

/**
 * Free a match result.
 *
 * @param ctx    Owning symbolic context; must not be NULL.
 * @param result Pointer to match result; must not be NULL.
 */
HALA_EXPORT void hala_sym_match_result_free(HalaSymContext* ctx,
                                             HalaMatchResult* result);

/* ═══════════════════════════════════════════════════════════════════
 * Rewrite rules
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Opaque rewrite rule handle.
 */
typedef struct HalaRewriteRule HalaRewriteRule;

/**
 * Create a rewrite rule: pattern → replacement.
 *
 * Example: create_rule(ctx, x+0, x) creates rule to eliminate +0
 *
 * @param ctx         Owning symbolic context; must not be NULL.
 * @param pattern     Pattern to match; must not be NULL.
 * @param replacement Replacement expression; must not be NULL.
 * @return            Rule handle, or NULL on error.
 */
HALA_EXPORT HalaRewriteRule* hala_sym_rule_create(HalaSymContext* ctx,
                                                   HalaSymExpr*    pattern,
                                                   HalaSymExpr*    replacement);

/**
 * Create a conditional rewrite rule.
 *
 * @param ctx         Owning symbolic context; must not be NULL.
 * @param pattern     Pattern to match; must not be NULL.
 * @param replacement Replacement expression; must not be NULL.
 * @param condition   Condition that must be satisfied; may be NULL.
 * @return            Rule handle, or NULL on error.
 */
HALA_EXPORT HalaRewriteRule* hala_sym_rule_create_cond(HalaSymContext* ctx,
                                                        HalaSymExpr*    pattern,
                                                        HalaSymExpr*    replacement,
                                                        HalaSymExpr*    condition);

/**
 * Destroy a rewrite rule.
 *
 * @param ctx  Owning symbolic context; must not be NULL.
 * @param rule Rule to destroy; may be NULL (no-op).
 */
HALA_EXPORT void hala_sym_rule_destroy(HalaSymContext* ctx,
                                        HalaRewriteRule* rule);

/**
 * Apply a rewrite rule once to an expression.
 *
 * @param ctx  Owning symbolic context; must not be NULL.
 * @param expr Expression to rewrite; must not be NULL.
 * @param rule Rewrite rule; must not be NULL.
 * @return     Rewritten expression, or original if no match.
 */
HALA_EXPORT HalaSymExpr* hala_sym_rewrite_once(HalaSymContext*  ctx,
                                                HalaSymExpr*     expr,
                                                HalaRewriteRule* rule);

/**
 * Apply a rewrite rule repeatedly until no more matches.
 *
 * @param ctx       Owning symbolic context; must not be NULL.
 * @param expr      Expression to rewrite; must not be NULL.
 * @param rule      Rewrite rule; must not be NULL.
 * @param max_steps Maximum number of rewrites (0 for unlimited).
 * @return          Rewritten expression, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_rewrite_all(HalaSymContext*  ctx,
                                               HalaSymExpr*     expr,
                                               HalaRewriteRule* rule,
                                               uint32_t         max_steps);

/**
 * Apply multiple rewrite rules in sequence.
 *
 * @param ctx        Owning symbolic context; must not be NULL.
 * @param expr       Expression to rewrite; must not be NULL.
 * @param rules      Array of rewrite rules; must not be NULL.
 * @param rule_count Number of rules.
 * @return           Rewritten expression, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_rewrite_rules(HalaSymContext*   ctx,
                                                 HalaSymExpr*      expr,
                                                 HalaRewriteRule** rules,
                                                 uint32_t          rule_count);

/* ═══════════════════════════════════════════════════════════════════
 * Rule sets
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Opaque rule set handle.
 */
typedef struct HalaRuleSet HalaRuleSet;

/**
 * Create an empty rule set.
 *
 * @param ctx Owning symbolic context; must not be NULL.
 * @return    Rule set handle, or NULL on error.
 */
HALA_EXPORT HalaRuleSet* hala_sym_ruleset_create(HalaSymContext* ctx);

/**
 * Destroy a rule set.
 *
 * @param ctx     Owning symbolic context; must not be NULL.
 * @param ruleset Rule set to destroy; may be NULL (no-op).
 */
HALA_EXPORT void hala_sym_ruleset_destroy(HalaSymContext* ctx,
                                           HalaRuleSet*    ruleset);

/**
 * Add a rule to a rule set.
 *
 * @param ctx     Owning symbolic context; must not be NULL.
 * @param ruleset Rule set; must not be NULL.
 * @param rule    Rule to add; must not be NULL.
 * @return        true on success, false on error.
 */
HALA_EXPORT bool hala_sym_ruleset_add(HalaSymContext*  ctx,
                                       HalaRuleSet*     ruleset,
                                       HalaRewriteRule* rule);

/**
 * Apply all rules in a rule set to an expression.
 *
 * @param ctx       Owning symbolic context; must not be NULL.
 * @param expr      Expression to rewrite; must not be NULL.
 * @param ruleset   Rule set; must not be NULL.
 * @param max_steps Maximum total rewrites (0 for unlimited).
 * @return          Rewritten expression, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_ruleset_apply(HalaSymContext* ctx,
                                                 HalaSymExpr*    expr,
                                                 HalaRuleSet*    ruleset,
                                                 uint32_t        max_steps);

/* ═══════════════════════════════════════════════════════════════════
 * Built-in rule sets
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Get the standard algebraic simplification rule set.
 *
 * Includes rules for:
 *   - Identity elimination (x+0, x*1, x^1)
 *   - Zero propagation (x*0)
 *   - Algebraic identities (x-x, x/x)
 *
 * @param ctx Owning symbolic context; must not be NULL.
 * @return    Rule set handle (owned by context, do not destroy).
 */
HALA_EXPORT HalaRuleSet* hala_sym_ruleset_algebraic(HalaSymContext* ctx);

/**
 * Get the trigonometric simplification rule set.
 *
 * @param ctx Owning symbolic context; must not be NULL.
 * @return    Rule set handle (owned by context, do not destroy).
 */
HALA_EXPORT HalaRuleSet* hala_sym_ruleset_trig(HalaSymContext* ctx);

/**
 * Get the logarithm simplification rule set.
 *
 * @param ctx Owning symbolic context; must not be NULL.
 * @return    Rule set handle (owned by context, do not destroy).
 */
HALA_EXPORT HalaRuleSet* hala_sym_ruleset_log(HalaSymContext* ctx);

/**
 * Get the power simplification rule set.
 *
 * @param ctx Owning symbolic context; must not be NULL.
 * @return    Rule set handle (owned by context, do not destroy).
 */
HALA_EXPORT HalaRuleSet* hala_sym_ruleset_power(HalaSymContext* ctx);

/* ═══════════════════════════════════════════════════════════════════
 * Advanced pattern operations
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Find all subexpressions matching a pattern.
 *
 * @param ctx         Owning symbolic context; must not be NULL.
 * @param expr        Expression to search; must not be NULL.
 * @param pattern     Pattern to match; must not be NULL.
 * @param out_matches Output array for matches; may be NULL to query count.
 * @param max_matches Maximum matches to return.
 * @return            Number of matches found.
 */
HALA_EXPORT int hala_sym_find_matches(HalaSymContext* ctx,
                                       HalaSymExpr*    expr,
                                       HalaSymExpr*    pattern,
                                       HalaSymExpr**   out_matches,
                                       int             max_matches);

/**
 * Replace all occurrences of a pattern.
 *
 * @param ctx         Owning symbolic context; must not be NULL.
 * @param expr        Expression to transform; must not be NULL.
 * @param pattern     Pattern to match; must not be NULL.
 * @param replacement Replacement expression; must not be NULL.
 * @return            Transformed expression, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_replace_all(HalaSymContext* ctx,
                                               HalaSymExpr*    expr,
                                               HalaSymExpr*    pattern,
                                               HalaSymExpr*    replacement);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* HALA_SYMBOLIC_PATTERN_H */
