#!/usr/bin/env python3
"""Compare the C++ valves with a direct five-node nonlinear transient solution."""
import math
import subprocess
import sys

from triode_reference import bias, currents, solve


FS = 192000
X, G, K, A, O = range(5)  # input capacitor / stopper junction, grid, cathode, plate, load


def stimulus(t):
    # A differentiated Gaussian overload, followed by a much smaller probe.
    # Positive then negative, zero net area, no sharp step at either boundary.
    def pulse(center, sigma):
        x = (t - center) / sigma
        return -x * math.exp((1 - x * x) / 2) if abs(x) < 10 else 0.
    return 5 * pulse(.003, .0003) + .075 * pulse(.010, .00015)


def passive(ck, fs):
    c = [[0.] * 5 for _ in range(5)]
    g = [[0.] * 5 for _ in range(5)]

    def branch(m, i, j, value):
        m[i][i] += value
        m[j][j] += value
        m[i][j] -= value
        m[j][i] -= value

    c[X][X] += 22e-9
    c[K][K] += ck
    branch(c, A, O, 22e-9)
    branch(c, A, K, .9e-12)
    branch(c, G, K, 2.3e-12)
    branch(c, G, A, 2.4e-12)
    branch(g, X, G, 1 / 68000)
    g[G][G] += 1e-6
    g[K][K] += 1 / 1500
    g[A][A] += 1 / 100000
    g[O][O] += 1 / 470000

    def matrix(sign):
        return [[2 * fs * ci + sign * gi for ci, gi in zip(cr, gr)]
                for cr, gr in zip(c, g)]
    return matrix(1), matrix(-1)


def exact(name, v):
    ia, ig, ik = currents(name, v[A] - v[K], v[G] - v[K])
    return [0., ig, -ik, ia, 0.]


def product(matrix, v):
    return [math.fsum(a * b for a, b in zip(row, v)) for row in matrix]


def reference(name, ck, fs, values):
    a, g, k = bias(name)[:3]
    v = [g, g, k, a, 0.]
    previous_u = 0.
    left, right = passive(ck, fs)
    old_i = exact(name, v)
    for u in values:
        # Direct integration of C dv/dt + G v + I(v) = b + Cin du/dt.
        rhs = [p - i for p, i in zip(product(right, v), old_i)]
        rhs[X] += 2 * fs * 22e-9 * (u - previous_u)
        rhs[A] += 2 * 300 / 100000
        previous_u = u
        for _ in range(14):
            inj = exact(name, v)
            err = [b - m - i for b, m, i in zip(rhs, product(left, v), inj)]
            if max(map(abs, err)) <= 4e-15:
                break
            # Centered differences in the physical node voltages. This does
            # not depend on the plugin's lookup tables or slope formulae.
            jac = [row[:] for row in left]
            for col in (G, K, A):
                up, down = v.copy(), v.copy()
                up[col] += 1e-5
                down[col] -= 1e-5
                plus, minus = exact(name, up), exact(name, down)
                for row in (G, K, A):
                    jac[row][col] += (plus[row] - minus[row]) / 2e-5
            v = [node + step for node, step in zip(v, solve(jac, err))]
        else:
            raise ArithmeticError("offline Newton iteration did not converge")
        old_i = inj
        yield (v[G], v[K], v[A], v[O], inj[G], inj[A])


def compare(test, expected):
    peak = 0.
    maxima = [0.] * 6
    for n, target in enumerate(expected):
        trial = test[n]
        if len(trial) != 6 or not all(map(math.isfinite, trial + target)):
            raise ValueError(f"invalid sample {n}")
        maxima = [max(high, abs(x - y)) for high, x, y in zip(maxima, trial, target)]
        peak = max(peak, abs(target[3]))
    return maxima, peak


def main(executable):
    values = [stimulus(n / FS) for n in range(round(.125 * FS) + 1)]
    stream = str(FS) + "\n" + "".join(f"{u:.17g}\n" for u in values)
    raw = subprocess.run([executable], input=stream, text=True, capture_output=True,
                         check=True, timeout=30).stdout.splitlines()
    if len(raw) != 2 * len(values):
        raise ValueError("unexpected number of measurements")
    for s, (name, ck) in enumerate((("RSD-1", 1e-6), ("RSD-2", 4.7e-6))):
        measurements = [tuple(map(float, line.split())) for line in raw[s::2]]
        maxima, _ = compare(measurements, reference(name, ck, FS, values))
        peak_ig = max(row[4] for row in measurements)
        min_vak = min(row[2] - row[1] for row in measurements)
        idle = bias(name)[1]
        shifted = measurements[round(.007 * FS)][0] - idle
        final = measurements[-1][0] - idle
        print(f"{name} {len(values)} samples, peak Ig {peak_ig*1e6:.4f} uA, "
              f"min Vak {min_vak:.4f} V, grid shifts {shifted:.6f} / {final:.6f} V")
        print("  Maximum absolute error in Vg Vk Va Vo Ig Ia (SI)",
              " ".join(f"{m:.4e}" for m in maxima))
        if not (peak_ig > 10e-6 and shifted < -.05 and abs(final) < .01 and min_vak > 20.):
            raise AssertionError(f"{name} missed overload or recovery")
        if max(maxima[:4]) > .5e-6 or max(maxima[4:]) > 10e-12:
            raise AssertionError(f"{name} transient differs from five-node reference")

        # Isolate finite-step effects. Solve the same continuous excitation
        # at four times the rate, comparing coincident instants through 12 ms.
        fs = 4 * FS
        fine = reference(name, ck, fs, (stimulus(n / fs) for n in range(round(.012 * fs) + 1)))
        diffs, peak = compare(measurements, (v for n, v in enumerate(fine) if n % 4 == 0))
        print(f"  4x reference, Vo peak {peak:.6f} V, max Vo delta {diffs[3]:.7f} V "
              f"({diffs[3] / peak:.5%} of peak), Ig {diffs[4]:.4e} A, Ia {diffs[5]:.4e} A")
        if diffs[3] / peak > 5e-4 or diffs[4] > 1e-8 or diffs[5] > 5e-7:
            raise AssertionError(f"{name} time-step comparison failed")


if __name__ == "__main__":
    main(sys.argv[1])
