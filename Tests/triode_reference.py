#!/usr/bin/env python3
"""Independent DC and small-signal fixtures for 12AX7 sections. SI units."""
from math import atan2, degrees, exp, isclose, log1p, pi, tan


# DAFx-11, table 1: G, mu, gamma, C, Gg, xi, Cg, Ig0.
FITS = {
    "RSD-1": (2.242e-3, 103.2, 1.260, 3.40, 6.177e-4, 1.314, 9.901, 8.025e-8),
    "RSD-2": (2.173e-3, 100.2, 1.280, 3.19, 5.911e-4, 1.358, 11.76, 4.527e-8),
    "EHX-1": (1.371e-3, 86.9, 1.349, 4.56, 3.263e-4, 1.156, 11.99, 3.917e-8),
}
# Independent Philips ECC83 single-section bias table (B+, Rk, typical Ia).
BIAS_TABLE = [(200, 1800, .65e-3), (250, 1500, .86e-3), (300, 1200, 1.11e-3),
              (350, 1000, 1.40e-3), (400, 820, 1.72e-3)]
AC_FIXTURES = {
    "RSD-1": (1e-6, (-26.99492268-16.74383971j, -57.43848727-4.49348158j,
                     -47.39718619+22.81683811j, -29.49830099+29.19972503j)),
    "RSD-2": (4.7e-6, (-43.76033987-24.31912147j, -57.00687057+.83701160j,
                       -46.26360761+22.31037637j, -29.28659200+28.50785757j)),
}


def soft(x, c):
    return max(0.0, x) + log1p(exp(-c * abs(x))) / c


def currents(name, vak, vgk):
    """Return Ia, Ig, Ik via equations 10–12. Retain the empirical grid offset."""
    g, mu, gamma, c, gg, xi, cg, ig0 = FITS[name]
    ik = g * soft(vgk + vak / mu, c) ** gamma
    ig = gg * soft(vgk, cg) ** xi + ig0
    return ik - ig, ig, ik


def bisect(f, lo, hi):
    if not f(lo) <= 0 <= f(hi):
        raise ValueError("unbracketed DC voltage")
    for _ in range(60):
        mid = (lo + hi) / 2
        if f(mid) <= 0:
            lo = mid
        else:
            hi = mid
    return (lo + hi) / 2


def bias(name, supply=300, rk=1500, ra=100e3, rg=1e6):
    """Nested scalar bisections. DC removes all capacitors and the series stopper."""
    def nodes(k):
        # Ig is independent of Vak. Solve Vg / Rg + Ig(Vg - Vk) = 0.
        g = bisect(lambda u: u / rg + currents(name, 0, u - k)[1], -4, 0)
        grid = currents(name, 0, g - k)[1]
        a = supply - ra * (k / rk - grid)
        return a, g

    def residual(k):
        a, g = nodes(k)
        return k / rk - currents(name, a - k, g - k)[2]

    k = bisect(residual, 0, rk * supply / ra)
    a, g = nodes(k)
    ia, ig, ik = currents(name, a - k, g - k)
    errors = ((supply - a) / ra - ia, g / rg + ig, k / rk - ik, ia + ig - ik)
    if not all(abs(err) < 1e-14 for err in errors):
        raise ArithmeticError(f"{name} KCL residuals (A) {errors}")
    return a, g, k, ia, ig


def solve(matrix, rhs):
    """Complex Gaussian elimination with partial pivoting."""
    m = [row + [value] for row, value in zip(matrix, rhs)]
    n = len(m)
    for k in range(n):
        pivot = max(range(k, n), key=lambda row: abs(m[row][k]))
        m[k], m[pivot] = m[pivot], m[k]
        m[k] = [v / m[k][k] for v in m[k]]
        for j in range(n):
            if j != k:
                m[j] = [x - m[j][k] * y for x, y in zip(m[j], m[k])]
    result = [row[-1] for row in m]
    for row, target in zip(matrix, rhs):
        if abs(sum(x * y for x, y in zip(row, result)) - target) > 1e-14:
            raise ArithmeticError("small-signal KCL residual exceeds 10 fA")
    return result


def small_signal(name, ck, frequency):
    """Continuous-time MNA. Unit AC source, 22 nF + 68k input, 22 nF + 470k output."""
    a, g, k = bias(name)[:3]
    G, mu, gamma, c, gg, xi, cg, _ = FITS[name]
    vgk = g - k
    eff = vgk + (a - k) / mu
    # Derivatives of the two independent currents at the operating point.
    d_ik = G * gamma * soft(eff, c) ** (gamma - 1) / (1 + exp(-c * eff))
    d_ig = gg * xi * soft(vgk, cg) ** (xi - 1) / (1 + exp(-cg * vgk))
    s = 2j * pi * frequency
    x, grid, cathode, plate, out = range(5)
    m = [[0j] * 5 for _ in range(5)]
    rhs = [0j] * 5

    def branch(i, j, y):
        m[i][i] += y
        m[j][j] += y
        m[i][j] -= y
        m[j][i] -= y

    m[x][x] += s * 22e-9
    rhs[x] += s * 22e-9
    branch(x, grid, 1 / 68e3)
    m[grid][grid] += 1 / 1e6
    m[plate][plate] += 1 / 100e3
    m[cathode][cathode] += 1 / 1500 + s * ck
    branch(plate, out, s * 22e-9)
    m[out][out] += 1 / 470e3
    branch(plate, grid, s * 2.4e-12)
    branch(grid, cathode, d_ig + s * 2.3e-12)
    branch(plate, cathode, d_ik / mu + s * .9e-12)
    # Ia = Ik - Ig. Controlled plate-to-cathode current equals gm * Vgk.
    gm = d_ik - d_ig
    m[plate][grid] += gm
    m[plate][cathode] -= gm
    m[cathode][grid] -= gm
    m[cathode][cathode] += gm
    return solve(m, rhs)[out]


def main():
    # Pinned node voltages verify that the offline fixture itself stays stable.
    expected = {
        "RSD-1": (204.353443482887, -.080250083582, 1.434818722882),
        "RSD-2": (201.620909017148, -.045270000587, 1.475754269744),
        "EHX-1": (201.235634758012, -.039170012962, 1.481524233649),
    }
    for fit in FITS:
        a, g, k, ia, ig = bias(fit)
        for value, target in zip((a, g, k), expected[fit]):
            if not isclose(value, target, rel_tol=0.0, abs_tol=1e-9):
                raise ArithmeticError(f"{fit} DC voltage {value} differs from {target}")
        print(f"{fit}  Va {a:.12f} V  Vg {g:.12f} V  Vk {k:.12f} V  "
              f"Ia {ia*1e3:.12f} mA  Ig {ig*1e9:.9f} nA")
        for vak, vgk in [(100, -1), (250, -2), (150, 0), (100, .5)]:
            ia, ig, _ = currents(fit, vak, vgk)
            print(f"  Vak {vak:3} V  Vgk {vgk:4.1f} V  Ia {ia*1e3:.9f} mA  "
                  f"Ig {ig*1e6:.9f} uA")
        print("  Comparison with Philips typical stage currents")
        for supply, rk, nominal in BIAS_TABLE:
            ia = bias(fit, supply, rk)[3]
            print(f"  {supply} V  Rk {rk:4} ohm  Ia {ia*1e3:.6f} mA  "
                  f"typical {nominal*1e3:.2f} mA  {ia/nominal-1:+.2%}")
        if fit in AC_FIXTURES:
            ck, gains = AC_FIXTURES[fit]
            for f, target in zip((82, 1000, 8000, 16000), gains):
                h = small_signal(fit, ck, f)
                if abs(h - target) > 1e-7:
                    raise ArithmeticError(f"{fit} at {f} Hz gain {h} differs from {target}")
                print(f"  {fit} {f:5} Hz  {h:.10f}  |H| {abs(h):.8f}"
                      f"  phase {degrees(atan2(h.imag, h.real)):.6f} deg")
                # Direct comparison targets for Tests/KhanTriodeTests.cpp.
                fs = 192000
                warped = small_signal(fit, ck, fs / pi * tan(pi * f / fs))
                print(f"    Trapezoidal 192 kHz  {warped:.10f}")


if __name__ == "__main__":
    main()
