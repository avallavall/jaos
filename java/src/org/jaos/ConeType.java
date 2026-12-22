// SPDX-License-Identifier: Apache-2.0
package org.jaos;

/**
 * A second-order cone, a rotated one, {@code 2 x0 x1 >= ||(x2, ...)||²}, or
 * an exponential one, {@code x0 >= x1 exp(x2 / x1)}.
 */
public enum ConeType {
    QUADRATIC(1), ROTATED(2), EXPONENTIAL(3);

    final int code;

    ConeType(int code) {
        this.code = code;
    }

    static ConeType of(int code) {
        return code == 3 ? EXPONENTIAL : code == 2 ? ROTATED : QUADRATIC;
    }
}
