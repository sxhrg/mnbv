/**
 * backtest.c -- Backtesting framework for trading strategies
 *
 * Event-driven backtesting with performance metrics
 * Pure C11 implementation
 */

#include "../include/hala_finance.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* Position structure */
typedef struct {
    char symbol[32];
    double quantity;
    double entry_price;
    double current_price;
} hala_position_t;

/* Trade structure */
typedef struct {
    char symbol[32];
    double quantity;
    double price;
    double timestamp;
    int is_buy;
} hala_trade_t;

/* Portfolio structure */
typedef struct {
    double cash;
    double initial_cash;
    hala_position_t *positions;
    int n_positions;
    int max_positions;
    hala_trade_t *trades;
    int n_trades;
    int max_trades;
    double *equity_curve;
    int n_equity_points;
} hala_portfolio_t;

/* Initialize portfolio */
hala_portfolio_t* hala_fin_portfolio_create(double initial_cash, int max_positions, int max_trades) {
    hala_portfolio_t *portfolio = (hala_portfolio_t*)malloc(sizeof(hala_portfolio_t));
    if (!portfolio) return NULL;

    portfolio->cash = initial_cash;
    portfolio->initial_cash = initial_cash;
    portfolio->n_positions = 0;
    portfolio->max_positions = max_positions;
    portfolio->n_trades = 0;
    portfolio->max_trades = max_trades;
    portfolio->n_equity_points = 0;

    portfolio->positions = (hala_position_t*)malloc(max_positions * sizeof(hala_position_t));
    portfolio->trades = (hala_trade_t*)malloc(max_trades * sizeof(hala_trade_t));
    portfolio->equity_curve = (double*)malloc(max_trades * sizeof(double));

    if (!portfolio->positions || !portfolio->trades || !portfolio->equity_curve) {
        free(portfolio->positions);
        free(portfolio->trades);
        free(portfolio->equity_curve);
        free(portfolio);
        return NULL;
    }

    return portfolio;
}

/* Free portfolio */
void hala_fin_portfolio_free(hala_portfolio_t *portfolio) {
    if (!portfolio) return;
    free(portfolio->positions);
    free(portfolio->trades);
    free(portfolio->equity_curve);
    free(portfolio);
}

/* Find position by symbol */
static int find_position(hala_portfolio_t *portfolio, const char *symbol) {
    for (int i = 0; i < portfolio->n_positions; i++) {
        if (strcmp(portfolio->positions[i].symbol, symbol) == 0) {
            return i;
        }
    }
    return -1;
}

/* Execute trade */
int hala_fin_execute_trade(hala_portfolio_t *portfolio, const char *symbol,
                           double quantity, double price, double timestamp, int is_buy) {
    if (!portfolio || portfolio->n_trades >= portfolio->max_trades) return -1;

    double cost = quantity * price;

    if (is_buy) {
        /* Buy order */
        if (cost > portfolio->cash) return -1; /* Insufficient funds */

        portfolio->cash -= cost;

        /* Update or create position */
        int pos_idx = find_position(portfolio, symbol);
        if (pos_idx >= 0) {
            hala_position_t *pos = &portfolio->positions[pos_idx];
            double total_cost = pos->quantity * pos->entry_price + cost;
            pos->quantity += quantity;
            pos->entry_price = total_cost / pos->quantity;
            pos->current_price = price;
        } else {
            if (portfolio->n_positions >= portfolio->max_positions) return -1;
            hala_position_t *pos = &portfolio->positions[portfolio->n_positions++];
            strncpy(pos->symbol, symbol, sizeof(pos->symbol) - 1);
            pos->quantity = quantity;
            pos->entry_price = price;
            pos->current_price = price;
        }
    } else {
        /* Sell order */
        int pos_idx = find_position(portfolio, symbol);
        if (pos_idx < 0) return -1; /* No position to sell */

        hala_position_t *pos = &portfolio->positions[pos_idx];
        if (quantity > pos->quantity) return -1; /* Insufficient shares */

        portfolio->cash += cost;
        pos->quantity -= quantity;
        pos->current_price = price;

        /* Remove position if fully closed */
        if (pos->quantity < 1e-6) {
            portfolio->positions[pos_idx] = portfolio->positions[--portfolio->n_positions];
        }
    }

    /* Record trade */
    hala_trade_t *trade = &portfolio->trades[portfolio->n_trades++];
    strncpy(trade->symbol, symbol, sizeof(trade->symbol) - 1);
    trade->quantity = quantity;
    trade->price = price;
    trade->timestamp = timestamp;
    trade->is_buy = is_buy;

    return 0;
}

/* Update position prices */
void hala_fin_update_prices(hala_portfolio_t *portfolio, const char *symbol, double price) {
    int pos_idx = find_position(portfolio, symbol);
    if (pos_idx >= 0) {
        portfolio->positions[pos_idx].current_price = price;
    }
}

/* Calculate portfolio value */
double hala_fin_portfolio_value(const hala_portfolio_t *portfolio) {
    double value = portfolio->cash;
    for (int i = 0; i < portfolio->n_positions; i++) {
        value += portfolio->positions[i].quantity * portfolio->positions[i].current_price;
    }
    return value;
}

/* Record equity point */
void hala_fin_record_equity(hala_portfolio_t *portfolio) {
    if (portfolio->n_equity_points < portfolio->max_trades) {
        portfolio->equity_curve[portfolio->n_equity_points++] = hala_fin_portfolio_value(portfolio);
    }
}

/* Backtest performance metrics */
typedef struct {
    double total_return;
    double annualized_return;
    double sharpe_ratio;
    double max_drawdown;
    double win_rate;
    int total_trades;
    int winning_trades;
    int losing_trades;
} hala_backtest_metrics_t;

/* Calculate backtest metrics */
void hala_fin_backtest_metrics(const hala_portfolio_t *portfolio, double rf_rate,
                               hala_backtest_metrics_t *metrics) {
    if (!portfolio || !metrics) return;

    memset(metrics, 0, sizeof(hala_backtest_metrics_t));

    /* Total return */
    double final_value = hala_fin_portfolio_value(portfolio);
    metrics->total_return = (final_value - portfolio->initial_cash) / portfolio->initial_cash;

    /* Annualized return (assuming daily data) */
    if (portfolio->n_equity_points > 0) {
        double years = portfolio->n_equity_points / 252.0;
        metrics->annualized_return = pow(1.0 + metrics->total_return, 1.0 / years) - 1.0;
    }

    /* Calculate returns from equity curve */
    if (portfolio->n_equity_points > 1) {
        double *returns = (double*)malloc((portfolio->n_equity_points - 1) * sizeof(double));
        if (returns) {
            for (int i = 0; i < portfolio->n_equity_points - 1; i++) {
                returns[i] = (portfolio->equity_curve[i + 1] - portfolio->equity_curve[i]) /
                            portfolio->equity_curve[i];
            }

            /* Sharpe ratio */
            metrics->sharpe_ratio = hala_fin_sharpe_ratio(returns, portfolio->n_equity_points - 1, rf_rate);

            /* Max drawdown */
            metrics->max_drawdown = hala_fin_max_drawdown(portfolio->equity_curve, portfolio->n_equity_points);

            free(returns);
        }
    }

    /* Trade statistics */
    metrics->total_trades = portfolio->n_trades;

    /* Calculate P&L for each trade pair (buy-sell) */
    for (int i = 0; i < portfolio->n_trades - 1; i++) {
        if (portfolio->trades[i].is_buy && !portfolio->trades[i + 1].is_buy) {
            if (strcmp(portfolio->trades[i].symbol, portfolio->trades[i + 1].symbol) == 0) {
                double pnl = (portfolio->trades[i + 1].price - portfolio->trades[i].price) *
                            portfolio->trades[i].quantity;
                if (pnl > 0) {
                    metrics->winning_trades++;
                } else if (pnl < 0) {
                    metrics->losing_trades++;
                }
            }
        }
    }

    if (metrics->winning_trades + metrics->losing_trades > 0) {
        metrics->win_rate = (double)metrics->winning_trades /
                           (metrics->winning_trades + metrics->losing_trades);
    }
}

/* Simple moving average crossover strategy */
void hala_fin_backtest_sma_crossover(const double *prices, int n,
                                     int short_window, int long_window,
                                     double initial_cash,
                                     hala_backtest_metrics_t *metrics) {
    if (n < long_window) return;

    hala_portfolio_t *portfolio = hala_fin_portfolio_create(initial_cash, 10, n);
    if (!portfolio) return;

    double *sma_short = (double*)malloc(n * sizeof(double));
    double *sma_long = (double*)malloc(n * sizeof(double));

    if (!sma_short || !sma_long) {
        free(sma_short);
        free(sma_long);
        hala_fin_portfolio_free(portfolio);
        return;
    }

    /* Calculate SMAs */
    hala_fin_rolling_mean(prices, n, short_window, sma_short);
    hala_fin_rolling_mean(prices, n, long_window, sma_long);

    int in_position = 0;

    /* Backtest loop */
    for (int i = long_window; i < n; i++) {
        double timestamp = (double)i;

        /* Update prices */
        hala_fin_update_prices(portfolio, "ASSET", prices[i]);

        /* Generate signals */
        int prev_idx = i - long_window;
        if (prev_idx >= 1) {
            int signal_buy = (sma_short[prev_idx] > sma_long[prev_idx]) &&
                           (sma_short[prev_idx - 1] <= sma_long[prev_idx - 1]);
            int signal_sell = (sma_short[prev_idx] < sma_long[prev_idx]) &&
                            (sma_short[prev_idx - 1] >= sma_long[prev_idx - 1]);

            if (signal_buy && !in_position) {
                double quantity = portfolio->cash / prices[i];
                if (hala_fin_execute_trade(portfolio, "ASSET", quantity, prices[i], timestamp, 1) == 0) {
                    in_position = 1;
                }
            } else if (signal_sell && in_position) {
                int pos_idx = find_position(portfolio, "ASSET");
                if (pos_idx >= 0) {
                    double quantity = portfolio->positions[pos_idx].quantity;
                    if (hala_fin_execute_trade(portfolio, "ASSET", quantity, prices[i], timestamp, 0) == 0) {
                        in_position = 0;
                    }
                }
            }
        }

        hala_fin_record_equity(portfolio);
    }

    /* Calculate metrics */
    hala_fin_backtest_metrics(portfolio, 0.0, metrics);

    free(sma_short);
    free(sma_long);
    hala_fin_portfolio_free(portfolio);
}
