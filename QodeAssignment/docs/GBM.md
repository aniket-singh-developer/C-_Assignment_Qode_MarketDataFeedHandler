# Geometric Brownian Motion (GBM)

## 1. Mathematical Background
Geometric Brownian Motion is a continuous-time stochastic process where the logarithm of the randomly varying quantity follows a Brownian motion (also called a Wiener process) with drift.
The Stochastic Differential Equation (SDE) is:
$$dS_t = \mu S_t dt + \sigma S_t dW_t$$
Where:
*   $S_t$: Price at time t
*   $\mu$: Drift (trend)
*   $\sigma$: Volatility
*   $W_t$: Wiener process (Brownian motion)

## 2. Implementation Details
### a. Box-Muller Transform
To generate $dW_t \sim N(0, dt)$, we use the Box-Muller transform to convert two uniform random variables $U_1, U_2$ into standard normal variables $Z_0, Z_1$.
```cpp
double z0 = sqrt(-2.0 * log(u1)) * cos(2.0 * M_PI * u2);
```

### b. Parameter Choices
*   **Drift ($\mu$)**: Randomized per symbol between -0.05 (bearish) and +0.05 (bullish).
*   **Volatility ($\sigma$)**: Randomized between 0.01 (1%) and 0.06 (6%).
*   **Time Step ($dt$)**: We use 0.001 (1ms) for high-frequency simulation.

## 3. Realism
*   **Spread**: Calculated as a percentage of price (0.05% - 0.2%).
*   **Volume**: Random volume, higher for larger price movements (heuristic).
*   We use 70% Quotes and 30% Trades to mimic typical market data ratios.
