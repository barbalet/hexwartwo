// Ellipsoidal Lambert azimuthal equal area, WGS84, in kilometres.
enum { W = 349, H = 409, N = W * H };
static const double R = 2.5 * 1.609344, dx = 2.5 * 1.609344 * 1.7320508075688772, X0 = -1460, Y0 = 1260,
                    deg = 0.017453292519943295, e = .08181919084262149;
static double qp, rq, s0, c0, stretch;
static double q(double s) { return (1 - e * e) * (s / (1 - e * e * s * s) + atanh(e * s) / e); }
static void projection(void) {
    qp = q(1);
    rq = 6378.137 * sqrt(qp / 2);
    double a = 43 * deg;
    s0 = q(sin(a)) / qp;
    c0 = sqrt(1 - s0 * s0);
    stretch = 6378.137 * cos(a) / (sqrt(1 - e * e * sin(a) * sin(a)) * rq * c0);
}
static Point project(Point geo) {
    double lon = (geo.x - 5.5) * deg, s = q(sin(geo.y * deg)) / qp, c = sqrt(1 - s * s);
    double b = rq * sqrt(2 / (1 + s0 * s + c0 * c * cos(lon)));
    return (Point){b * stretch * c * sin(lon), b / stretch * (c0 * s - s0 * c * cos(lon))};
}
static Point inverse(Point p) {
    double x = p.x / stretch, y = p.y * stretch, r = hypot(x, y);
    if (!r)
        return (Point){5.5, 43};
    double a = 2 * asin(r / (2 * rq)), u = sin(a), v = cos(a);
    double target = qp * (v * s0 + y * u * c0 / r), s = target / qp;
    for (int j = 0; j < 4; j++) {
        double m = 1 - e * e * s * s;
        s += (target - q(s)) * m * m / (2 * (1 - e * e));
    }
    return (Point){5.5 + atan2(x * u, r * c0 * v - y * s0 * u) / deg, asin(s) / deg};
}
static Point center(int p) {
    return (Point){X0 + dx * (p % W + (p / W % 2) * .5), Y0 - p / W * 1.5 * R};
}
static int neighbor(int p, int k) {
    int d = p / W % 2, delta[] = {-W + d, 1, W + d, W + d - 1, -1, -W + d - 1};
    int z = p + delta[k];
    return z >= 0 && z < N && abs(z % W - p % W) <= 1 ? z : -1;
}
static double sq(double x) { return x * x; }
static double distance2(Point a, Point b) { return sq(a.x - b.x) + sq(a.y - b.y); }
static int nearest(Point a) {
    int r = lround((Y0 - a.y) / (1.5 * R)), c = lround((a.x - X0) / dx);
    double best = 1e30;
    int result = -1;
    for (int y = r - 1; y <= r + 1; y++)
        for (int x = c - 1; x <= c + 1; x++) {
            if (x < 0 || y < 0 || x >= W || y >= H)
                continue;
            int i = y * W + x;
            double d = distance2(center(i), a);
            if (d < best) {
                best = d;
                result = i;
            }
        }
    return result;
}
