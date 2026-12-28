"""Giants' 16-bit vector / 40-bit quaternion spline tracks, evaluated in batches."""
import math
import struct
import numpy as np


class Rotation:
    def __init__(self, matrix):
        self.matrix = matrix

    def as_matrix(self):
        return self.matrix

    def apply(self, xyz):
        return xyz @ self.matrix.T

    @classmethod
    def from_euler(cls, order, angles, degrees):
        result = np.eye(3)
        for letter, angle in zip(order, np.atleast_1d(angles)):
            theta = math.radians(angle) if degrees else angle
            i = "xyz".index(letter.lower())
            j, k = (i + 1) % 3, (i + 2) % 3
            r = np.eye(3)
            r[j, j] = r[k, k] = math.cos(theta)
            r[k, j], r[j, k] = math.sin(theta), -math.sin(theta)
            result = result @ r if letter.isupper() else r @ result
        return cls(result)

    @classmethod
    def from_quat(cls, q):
        x, y, z, w = (q / np.linalg.norm(q, axis=1, keepdims=True)).T
        return cls(np.stack([
            1-2*(y*y+z*z), 2*(x*y-z*w), 2*(x*z+y*w),
            2*(x*y+z*w), 1-2*(x*x+z*z), 2*(y*z-x*w),
            2*(x*z-y*w), 2*(y*z+x*w), 1-2*(x*x+y*y)
        ], axis=1).reshape(-1, 3, 3))


def evaluate(points, degree, knots, frames):
    # Vectorized de Boor evaluation at all integer samples of this block.
    span = np.searchsorted(knots, frames, side="right").clip(degree+1, len(points)) - 1
    data = points[span[:, None] + np.arange(-degree, 1)]
    for step in range(1, degree + 1):
        left = span[:, None] + np.arange(step-degree, 1)
        lo = knots[left]
        hi = knots[left + degree + 1 - step]
        alpha = ((frames[:, None] - lo) / (hi - lo))[:, :, None]
        data[:, step:] = data[:, step-1:-1] * (1-alpha) + alpha * data[:, step:]
    return data[:, degree]


def decode(data, tracks, blocks, count, stride):
    if not (0 < tracks <= 512 and 0 < blocks <= 128 and 0 < count <= 4096 and 1 < stride <= 256):
        raise ValueError("Unsupported animation dimensions")
    pos = 0
    result = np.zeros((count, tracks, 12))
    result[:, :, 7:11] = 1

    def read(dtype, n):
        nonlocal pos
        values = np.frombuffer(data, dtype, n, pos)
        pos += values.nbytes
        return values

    def align(n=4):
        nonlocal pos
        pos = (pos + n - 1) & -n

    def header():
        nonlocal pos
        last, degree = struct.unpack_from("<HB", data, pos)
        pos += 3
        if degree > 4 or last < degree or last > 2048:
            raise ValueError("Unsupported spline")
        return last+1, degree, read('u1', last+degree+2).astype(float)

    def vector(flags, dest):
        moving = [i for i in range(3) if flags & (16 << i)]
        if moving:
            n, degree, knots = header()
            align()
        bounds = []
        for i in range(3):
            if i in moving:
                bounds.append(read('<f4', 2))
            elif flags & (1 << i):
                dest[:, i] = read('<f4', 1)[0]
        if moving:
            a, b = np.asarray(bounds, dtype=float).T
            q = read('<u2', n*len(moving)).reshape(n, -1)
            dest[:, moving] = evaluate(a + (q / 65535.) * (b-a), degree, knots, frames)
        align()

    for block in range(blocks):
        start = block * (stride-1)
        target = result[start:start+stride]
        frames = np.arange(len(target), dtype=float)
        for index, (fmt, trans, rot, scale) in enumerate(struct.iter_unpack('4B', read('u1', 4*tracks))):
            if fmt != 0x45:
                raise ValueError("Unexpected track encoding")
            dst = target[:, index]
            vector(trans, dst[:, :3])
            if rot:
                spline = rot & 240
                n = 1
                if spline:
                    n, degree, knots = header()
                raw = read('u1', n*5).reshape(n, 5).astype(np.int64)
                codes = raw @ np.array([1,256,65536,16777216,4294967296], dtype=np.int64)
                axis = (codes >> 36) & 3
                xyz = (((codes[:, None] >> np.array([0,12,24])) & 4095) - 2047) * (math.sqrt(2)/4094)
                q = np.empty((n,4))
                q[np.arange(4) != axis[:, None]] = xyz.ravel()
                q[np.arange(n),axis] = np.sqrt(np.maximum(0, 1-(xyz*xyz).sum(1))) * (1-2*((codes >> 38)&1))
                dst[:, 4:8] = evaluate(q, degree, knots, frames) if spline else q
                align()
            vector(scale, dst[:, 8:11])
        align(16)
    return result
