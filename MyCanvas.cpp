// MyCanvas.cpp
//
// Implements the two assignment problems inside the Canvas/GLUT framework.
//
// Problem 1  -  Circle Rasterization
//   The user clicks and drags to define a circle (center + radius) in
//   continuous pixel space.  On mouse release the program selects every
//   grid point whose distance to the circumference is less than half a
//   cell width, highlights them blue, and draws the original circle (blue,
//   thick) plus tight inner/outer circles (red, thin) around the selection.
//
// Problem 2  -  Best-Fit Circle
//   The user toggles grid points blue then presses G to fit a circle by
//   algebraic least squares.  Pressing C resets the grid.
//
// Controls
//   1          Switch to Problem 1
//   2          Switch to Problem 2
//   G          (Problem 2) Compute and display best-fit circle
//   E          (Problem 2) Compute and display best-fit ellipse
//   C          (Problem 2) Clear selection
//   ESC        Quit

#include "MyCanvas.h"
#include <cmath>
#include <cstring>   // memset
#include <iostream>

// ---------------------------------------------------------------------------
// Colour table
// ---------------------------------------------------------------------------
const MyCanvas::RGB MyCanvas::COLOR_GRAY  = { 180, 180, 180 };
const MyCanvas::RGB MyCanvas::COLOR_BLUE  = {   0,   0, 220 };
const MyCanvas::RGB MyCanvas::COLOR_RED   = { 220,   0,   0 };
const MyCanvas::RGB MyCanvas::COLOR_GREEN = {   0, 180,   0 };

// ---------------------------------------------------------------------------
// Construction / destruction
// ---------------------------------------------------------------------------

MyCanvas::MyCanvas()
    : _mode(AppMode::Problem1)
    , _p1Dragging(false)
    , _p1CenterX(0.0f), _p1CenterY(0.0f), _p1Radius(0.0f)
    , _p1InnerRadius(0.0f), _p1OuterRadius(0.0f)
    , _p2FitValid(false)
    , _p2FitCenterX(0.0f), _p2FitCenterY(0.0f), _p2FitRadius(0.0f)
    , _p2EllipseValid(false)
    , _p2EllipseCx(0.0f), _p2EllipseCy(0.0f)
    , _p2EllipseA(0.0f),  _p2EllipseB(0.0f), _p2EllipseAngle(0.0f)
{
    memset(_p1Selected, 0, sizeof(_p1Selected));
    memset(_p2Selected, 0, sizeof(_p2Selected));
}

MyCanvas::~MyCanvas()
{
}

// ---------------------------------------------------------------------------
// Coordinate helpers
// ---------------------------------------------------------------------------

float MyCanvas::cellWidth() const
{
    // Horizontal spacing: canvas width divided evenly across all columns.
    return static_cast<float>(_width) / static_cast<float>(GRID_COLS);
}

float MyCanvas::cellHeight() const
{
    // Vertical spacing: canvas height divided evenly across all rows.
    return static_cast<float>(_height) / static_cast<float>(GRID_ROWS);
}

void MyCanvas::gridToPixel(int col, int row, float& px, float& py) const
{
    // The centre of a cell sits at half a cell dimension from the leading
    // edge of that cell, computed independently for X and Y.
    px = col * cellWidth()  + cellWidth()  * 0.5f;
    py = row * cellHeight() + cellHeight() * 0.5f;
}

void MyCanvas::pixelToGrid(float px, float py, float& col, float& row) const
{
    col = px / cellWidth()  - 0.5f;
    row = py / cellHeight() - 0.5f;
}

// ---------------------------------------------------------------------------
// Shared grid drawing
// ---------------------------------------------------------------------------

void MyCanvas::drawGrid()
{
    for (int row = 0; row < GRID_ROWS; ++row)
    {
        for (int col = 0; col < GRID_COLS; ++col)
        {
            float px, py;
            gridToPixel(col, row, px, py);
            drawPoint(static_cast<GLint>(px), static_cast<GLint>(py),
                      COLOR_GRAY.r, COLOR_GRAY.g, COLOR_GRAY.b);
        }
    }
}

// ===========================================================================
// Problem 1  -  Circle Rasterization
// ===========================================================================

// ---------------------------------------------------------------------------
// selectGridPoints
//
// For every grid point, compute its Euclidean distance to the user's circle
// circumference:
//
//   dist_to_circumference = | distance(point, center) - radius |
//
// A point is selected if that distance is less than half the grid cell size,
// i.e. it falls inside the annular band [R - h/2, R + h/2] where h is the
// cell size.  This keeps the selection in continuous pixel space — the circle
// center is never snapped.
//
// After selection, inner and outer radii are found as the minimum and maximum
// distances of selected points from the circle center.
// ---------------------------------------------------------------------------
void MyCanvas::selectGridPoints()
{
    memset(_p1Selected, 0, sizeof(_p1Selected));

    // Use the smaller of the two half-spacings as the selection threshold.
    // A grid point qualifies when its annular distance to the circumference
    // is less than this value, ensuring the band width is proportional to
    // the actual cell dimensions even when the window is not square.
    const float halfCellW  = cellWidth()  * 0.5f;
    const float halfCellH  = cellHeight() * 0.5f;
    const float halfCell   = (halfCellW < halfCellH) ? halfCellW : halfCellH;

    bool  anySelected      = false;
    float minDist          =  1e30f;
    float maxDist          = -1e30f;

    for (int row = 0; row < GRID_ROWS; ++row)
    {
        for (int col = 0; col < GRID_COLS; ++col)
        {
            // Pixel-space position of this grid point
            float px, py;
            gridToPixel(col, row, px, py);

            // Distance from this grid point to the circle center
            const float dx = px - _p1CenterX;
            const float dy = py - _p1CenterY;
            const float distToCenter = std::sqrtf(dx * dx + dy * dy);

            // Distance from this grid point to the nearest point on the
            // circumference (the annular distance)
            const float distToCircle = std::fabsf(distToCenter - _p1Radius);

            if (distToCircle < halfCell)
            {
                _p1Selected[row][col] = true;
                anySelected = true;

                if (distToCenter < minDist) minDist = distToCenter;
                if (distToCenter > maxDist) maxDist = distToCenter;
            }
        }
    }

    // Inner/outer radii are the min/max distances of selected points from
    // the center — they form tight bounding circles around the selection.
    _p1InnerRadius = anySelected ? minDist : _p1Radius;
    _p1OuterRadius = anySelected ? maxDist : _p1Radius;
}

// ---------------------------------------------------------------------------
// drawProblem1
// ---------------------------------------------------------------------------
void MyCanvas::drawProblem1()
{
    // 1. Gray grid (all 400 points)
    drawGrid();

    // 2. If no circle has been started yet, we're done.
    if (_p1Radius < 1.0f && !_p1Dragging)
        return;

    // 3. While dragging, just show the live circle in blue so the user can
    //    see what they are drawing.  On release (_p1Dragging == false) show
    //    the full highlighted result.
    if (_p1Dragging)
    {
        // Live preview circle
        drawCircle(static_cast<GLint>(_p1CenterX),
                   static_cast<GLint>(_p1CenterY),
                   static_cast<GLuint>(_p1Radius),
                   COLOR_BLUE.r, COLOR_BLUE.g, COLOR_BLUE.b);
        return;
    }

    // 4. After release: overlay selected grid points in blue
    for (int row = 0; row < GRID_ROWS; ++row)
    {
        for (int col = 0; col < GRID_COLS; ++col)
        {
            if (_p1Selected[row][col])
            {
                float px, py;
                gridToPixel(col, row, px, py);
                drawPoint(static_cast<GLint>(px), static_cast<GLint>(py),
                          COLOR_BLUE.r, COLOR_BLUE.g, COLOR_BLUE.b);
            }
        }
    }

    // 5. User circle  –  blue, drawn thick.
    //    Canvas::drawCircle uses a 72-segment GL_LINE_LOOP so "thick" is
    //    achieved by drawing it three times with 1-pixel offsets, which
    //    produces a visually heavier stroke without requiring a GL state
    //    change (glLineWidth is set once in Canvas::create).
    const GLint cx = static_cast<GLint>(_p1CenterX);
    const GLint cy = static_cast<GLint>(_p1CenterY);
    const GLuint r = static_cast<GLuint>(_p1Radius);

    drawCircle(cx,     cy,     r,     COLOR_BLUE.r, COLOR_BLUE.g, COLOR_BLUE.b);
    drawCircle(cx + 1, cy,     r,     COLOR_BLUE.r, COLOR_BLUE.g, COLOR_BLUE.b);
    drawCircle(cx,     cy + 1, r,     COLOR_BLUE.r, COLOR_BLUE.g, COLOR_BLUE.b);
    drawCircle(cx + 1, cy + 1, r,     COLOR_BLUE.r, COLOR_BLUE.g, COLOR_BLUE.b);

    // 6. Inner and outer bounding circles  –  red, single stroke.
    drawCircle(cx, cy, static_cast<GLuint>(_p1InnerRadius),
               COLOR_RED.r, COLOR_RED.g, COLOR_RED.b);
    drawCircle(cx, cy, static_cast<GLuint>(_p1OuterRadius),
               COLOR_RED.r, COLOR_RED.g, COLOR_RED.b);
}

// ===========================================================================
// Problem 2  -  Best-Fit Circle
// ===========================================================================

// ---------------------------------------------------------------------------
// gaussianElim3x3
//
// Solves the 3x3 system  M * x = b  by Gaussian elimination with partial
// pivoting (choosing the largest absolute pivot in each column to minimise
// floating-point cancellation).
//
// Returns false if the matrix is singular (pivot smaller than a small
// epsilon), indicating the points are collinear or degenerate.
// ---------------------------------------------------------------------------
bool MyCanvas::gaussianElim3x3(double M[3][3], double b[3], double x[3])
{
    const double EPSILON = 1e-14;

    // Augmented matrix [M | b]
    double A[3][4];
    for (int i = 0; i < 3; ++i)
    {
        for (int j = 0; j < 3; ++j)
            A[i][j] = M[i][j];
        A[i][3] = b[i];
    }

    // Forward elimination with partial pivoting
    for (int col = 0; col < 3; ++col)
    {
        // Find the row with the largest absolute value in this column
        int pivotRow = col;
        double maxVal = std::fabs(A[col][col]);
        for (int row = col + 1; row < 3; ++row)
        {
            double val = std::fabs(A[row][col]);
            if (val > maxVal)
            {
                maxVal    = val;
                pivotRow  = row;
            }
        }

        if (maxVal < EPSILON)
            return false;   // singular: points are collinear / coincident

        // Swap pivot row into position
        if (pivotRow != col)
        {
            for (int j = 0; j <= 3; ++j)
                std::swap(A[col][j], A[pivotRow][j]);
        }

        // Eliminate entries below the pivot
        for (int row = col + 1; row < 3; ++row)
        {
            double factor = A[row][col] / A[col][col];
            for (int j = col; j <= 3; ++j)
                A[row][j] -= factor * A[col][j];
        }
    }

    // Back substitution
    for (int i = 2; i >= 0; --i)
    {
        double sum = A[i][3];
        for (int j = i + 1; j < 3; ++j)
            sum -= A[i][j] * x[j];
        x[i] = sum / A[i][i];
    }

    return true;
}

// ---------------------------------------------------------------------------
// fitCircle
//
// Fits a circle to all selected grid points using an algebraic least-squares
// approach (Coope 1993).
//
// The general circle equation  (x-a)^2 + (y-b)^2 = r^2  expands to:
//
//   x^2 + y^2 - 2a*x - 2b*y + (a^2 + b^2 - r^2) = 0
//
// Substituting  u = -2a,  v = -2b,  w = a^2+b^2-r^2  gives the linear form:
//
//   u*x  +  v*y  +  w  =  -(x^2 + y^2)
//
// For N points this is over-determined; the least-squares solution minimises
// the sum of squared algebraic residuals.  The normal equations reduce to a
// 3x3 system built from the sums:
//
//   [ Sum(x^2)   Sum(xy)  Sum(x) ] [u]   [ -Sum((x^2+y^2)*x) ]
//   [ Sum(xy)    Sum(y^2) Sum(y) ] [v] = [ -Sum((x^2+y^2)*y) ]
//   [ Sum(x)     Sum(y)   N      ] [w]   [ -Sum(x^2+y^2)      ]
//
// Numerical stability:  before forming the sums we translate all coordinates
// so that their centroid is at the origin and scale them so that the average
// distance from the centroid is 1.  After solving, the fitted center and
// radius are mapped back to pixel space.
// ---------------------------------------------------------------------------
bool MyCanvas::fitCircle()
{
    // Collect selected pixel-space coordinates
    std::vector<float> xs, ys;
    for (int row = 0; row < GRID_ROWS; ++row)
    {
        for (int col = 0; col < GRID_COLS; ++col)
        {
            if (_p2Selected[row][col])
            {
                float px, py;
                gridToPixel(col, row, px, py);
                xs.push_back(px);
                ys.push_back(py);
            }
        }
    }

    const int N = static_cast<int>(xs.size());
    if (N < 3)
    {
        std::cout << "fitCircle: need at least 3 points (have " << N << ").\n";
        return false;
    }

    // ------------------------------------------------------------------
    // Step 1 – Centring: translate so the centroid is at the origin.
    // ------------------------------------------------------------------
    double cx = 0.0, cy = 0.0;
    for (int i = 0; i < N; ++i)
    {
        cx += xs[i];
        cy += ys[i];
    }
    cx /= N;
    cy /= N;

    // ------------------------------------------------------------------
    // Step 2 – Scaling: divide by the mean distance from the centroid
    //          so that coordinates have unit average magnitude.  This
    //          balances the magnitudes of the sums in the normal equations.
    // ------------------------------------------------------------------
    double scale = 0.0;
    for (int i = 0; i < N; ++i)
    {
        const double dx = xs[i] - cx;
        const double dy = ys[i] - cy;
        scale += std::sqrt(dx * dx + dy * dy);
    }
    scale /= N;

    if (scale < 1e-10)
    {
        std::cout << "fitCircle: points are coincident – cannot fit.\n";
        return false;
    }

    // Normalised coordinates
    std::vector<double> xn(N), yn(N);
    for (int i = 0; i < N; ++i)
    {
        xn[i] = (xs[i] - cx) / scale;
        yn[i] = (ys[i] - cy) / scale;
    }

    // ------------------------------------------------------------------
    // Step 3 – Build the 3x3 normal-equations matrix and RHS vector
    //          using the normalised coordinates.
    // ------------------------------------------------------------------
    double sumX2 = 0, sumXY = 0, sumY2 = 0;
    double sumX  = 0, sumY  = 0;
    double rhsU  = 0, rhsV  = 0, rhsW  = 0;

    for (int i = 0; i < N; ++i)
    {
        const double x  = xn[i], y  = yn[i];
        const double x2 = x * x, y2 = y * y;
        const double r2 = x2 + y2;

        sumX2 += x2;
        sumXY += x * y;
        sumY2 += y2;
        sumX  += x;
        sumY  += y;
        rhsU  -= r2 * x;
        rhsV  -= r2 * y;
        rhsW  -= r2;
    }

    double M[3][3] =
    {
        { sumX2, sumXY, sumX },
        { sumXY, sumY2, sumY },
        { sumX,  sumY,  static_cast<double>(N) }
    };
    double b[3] = { rhsU, rhsV, rhsW };
    double sol[3];

    if (!gaussianElim3x3(M, b, sol))
    {
        std::cout << "fitCircle: points appear collinear – no unique circle.\n";
        return false;
    }

    // ------------------------------------------------------------------
    // Step 4 – Recover circle parameters in normalised space.
    //
    //   u = -2a_n,  v = -2b_n,  w = a_n^2 + b_n^2 - r_n^2
    //   => a_n = -u/2,  b_n = -v/2
    //      r_n = sqrt(a_n^2 + b_n^2 - w)
    // ------------------------------------------------------------------
    const double an = -sol[0] * 0.5;
    const double bn = -sol[1] * 0.5;
    const double rn2 = an * an + bn * bn - sol[2];

    if (rn2 <= 0.0)
    {
        std::cout << "fitCircle: degenerate solution (r^2 <= 0).\n";
        return false;
    }

    const double rn = std::sqrt(rn2);

    // ------------------------------------------------------------------
    // Step 5 – Map back to pixel space by reversing the centring/scaling.
    // ------------------------------------------------------------------
    _p2FitCenterX = static_cast<float>(an * scale + cx);
    _p2FitCenterY = static_cast<float>(bn * scale + cy);
    _p2FitRadius  = static_cast<float>(rn * scale);

    return true;
}

// ---------------------------------------------------------------------------
// drawProblem2
// ---------------------------------------------------------------------------
void MyCanvas::drawProblem2()
{
    // 1. Draw all grid points; selected ones appear blue.
    for (int row = 0; row < GRID_ROWS; ++row)
    {
        for (int col = 0; col < GRID_COLS; ++col)
        {
            float px, py;
            gridToPixel(col, row, px, py);

            if (_p2Selected[row][col])
                drawPoint(static_cast<GLint>(px), static_cast<GLint>(py),
                          COLOR_BLUE.r, COLOR_BLUE.g, COLOR_BLUE.b);
            else
                drawPoint(static_cast<GLint>(px), static_cast<GLint>(py),
                          COLOR_GRAY.r, COLOR_GRAY.g, COLOR_GRAY.b);
        }
    }

    // 2. If a valid circle fit is available, draw the best-fit circle in blue.
    if (_p2FitValid)
    {
        drawCircle(static_cast<GLint>(_p2FitCenterX),
                   static_cast<GLint>(_p2FitCenterY),
                   static_cast<GLuint>(_p2FitRadius),
                   COLOR_BLUE.r, COLOR_BLUE.g, COLOR_BLUE.b);
    }

    // 3. If a valid ellipse fit is available, draw it in green.
    if (_p2EllipseValid)
    {
        drawEllipse();
    }
}

// ===========================================================================
// Problem 2 extra credit  -  Best-Fit Ellipse (Fitzgibbon 1999)
// ===========================================================================

// ---------------------------------------------------------------------------
// solveCubicDepressed
//
// Solves  t^3 + p*t + q = 0  for all three real roots using the trigonometric
// method (Vieta's substitution).  For a depressed cubic derived from a real
// symmetric generalised eigenproblem the discriminant is non-negative, so
// three real roots always exist.  When the discriminant is zero or slightly
// negative due to floating-point rounding the function clamps to give a
// repeated real root rather than complex results.
//
// Output: r0, r1, r2 in ascending order.
// ---------------------------------------------------------------------------
void MyCanvas::solveCubicDepressed(double p, double q,
                                   double& r0, double& r1, double& r2)
{
    // Discriminant of the depressed cubic: D = -(4p^3 + 27q^2).
    // Three distinct real roots when D > 0.
    const double disc = -(4.0 * p * p * p + 27.0 * q * q);

    if (disc >= 0.0)
    {
        // Three real roots via the trigonometric formula.
        // m = 2 * sqrt(-p/3)
        const double m     = 2.0 * std::sqrt(-p / 3.0);
        const double theta = std::acos(3.0 * q / (p * m)) / 3.0;
        const double pi23  = 2.0 * std::acos(-1.0) / 3.0;

        double roots[3];
        roots[0] = m * std::cos(theta);
        roots[1] = m * std::cos(theta - pi23);
        roots[2] = m * std::cos(theta - 2.0 * pi23);

        // Sort ascending via simple selection sort (only 3 elements).
        for (int i = 0; i < 2; ++i)
            for (int j = i + 1; j < 3; ++j)
                if (roots[j] < roots[i])
                    std::swap(roots[i], roots[j]);

        r0 = roots[0]; r1 = roots[1]; r2 = roots[2];
    }
    else
    {
        // One real root (Cardano), two complex — use the real root three
        // times as a fallback so callers always get three values.
        const double sqrtDisc = std::sqrt(-disc / 108.0);
        const double cbrtP    = std::pow( -q / 2.0 + sqrtDisc, 1.0 / 3.0);
        const double cbrtQ    = std::pow( -q / 2.0 - sqrtDisc, 1.0 / 3.0);
        const double realRoot = cbrtP + cbrtQ;
        r0 = r1 = r2 = realRoot;
    }
}

// ---------------------------------------------------------------------------
// nullVector3x3
//
// Finds a unit null vector of a 3x3 matrix that is known to have rank <= 2
// (i.e. a near-singular matrix arising from an exact or near eigenvalue).
//
// Method: for a rank-2 matrix, any two linearly independent rows span R^2,
// and their cross product is perpendicular to both — i.e. it lies in the
// null space.  We compute all three pairwise row cross-products and return
// the one with the largest magnitude (most numerically reliable).
// This avoids all dependence on row-swap order from Gaussian elimination.
//
// Returns false if all cross-products are near-zero (matrix has rank < 2,
// meaning the eigenvalue is degenerate in a way that prevents a unique fit).
// ---------------------------------------------------------------------------
bool MyCanvas::nullVector3x3(double A[3][3], double v[3])
{
    const double EPSILON = 1e-14;

    // The three rows of A.
    const double* r0 = A[0];
    const double* r1 = A[1];
    const double* r2 = A[2];

    // Cross products of each pair of rows.
    double c01[3], c02[3], c12[3];

    c01[0] = r0[1]*r1[2] - r0[2]*r1[1];
    c01[1] = r0[2]*r1[0] - r0[0]*r1[2];
    c01[2] = r0[0]*r1[1] - r0[1]*r1[0];

    c02[0] = r0[1]*r2[2] - r0[2]*r2[1];
    c02[1] = r0[2]*r2[0] - r0[0]*r2[2];
    c02[2] = r0[0]*r2[1] - r0[1]*r2[0];

    c12[0] = r1[1]*r2[2] - r1[2]*r2[1];
    c12[1] = r1[2]*r2[0] - r1[0]*r2[2];
    c12[2] = r1[0]*r2[1] - r1[1]*r2[0];

    double len01 = c01[0]*c01[0] + c01[1]*c01[1] + c01[2]*c01[2];
    double len02 = c02[0]*c02[0] + c02[1]*c02[1] + c02[2]*c02[2];
    double len12 = c12[0]*c12[0] + c12[1]*c12[1] + c12[2]*c12[2];

    // Pick the cross-product with the largest squared magnitude.
    double* best   = c01;
    double  bestL2 = len01;
    if (len02 > bestL2) { best = c02; bestL2 = len02; }
    if (len12 > bestL2) { best = c12; bestL2 = len12; }

    if (bestL2 < EPSILON)
        return false;   // all rows are parallel or zero — rank < 2

    double len = std::sqrt(bestL2);
    v[0] = best[0] / len;
    v[1] = best[1] / len;
    v[2] = best[2] / len;
    return true;
}

// ---------------------------------------------------------------------------
// fitzgibbonEigenvector
//
// Solves the 3x3 generalised eigenproblem  T * v1 = lambda * C11 * v1  to
// find the eigenvector corresponding to the unique eigenvalue lambda that
// satisfies  v1' * C11 * v1 > 0  (the ellipse solution in the Fitzgibbon
// reduction).
//
// Method:
//   1. Compute the characteristic polynomial  det(T - lambda*C11) = 0,
//      a cubic in lambda, by expanding the determinant symbolically.
//   2. Convert to depressed form and solve with solveCubicDepressed().
//   3. For each root, compute the null vector of (T - lambda*C11) and
//      check the ellipse-selection criterion v1'*C11*v1 > 0.
//
// T   is the 3x3 Schur complement (symmetric).
// C11 is the top-left 3x3 of the Fitzgibbon constraint matrix (symmetric
//     indefinite — it encodes 4AC - B^2 = 1).
// ---------------------------------------------------------------------------
bool MyCanvas::fitzgibbonEigenvector(const double T[3][3],
                                     const double C11[3][3],
                                     double v1[3])
{
    // -----------------------------------------------------------------------
    // Characteristic polynomial of the pencil (T - lambda*C11).
    //
    // For a 3x3 matrix pencil (A - lambda*B) the characteristic polynomial
    // is a cubic:  -lambda^3 + c2*lambda^2 - c1*lambda + c0 = 0,
    // or equivalently  lambda^3 - c2*lambda^2 + c1*lambda - c0 = 0.
    //
    // We compute the coefficients by expanding
    //   det(T - lambda*C11)
    // = det(T) - lambda * d/d(lambda)[det at lambda=0] + ...
    //
    // Using the identity for the derivative of a determinant:
    //   coeff of lambda^k = (-1)^k * sum of k-th order principal minors of
    //   the pencil with C11 replacing k columns of T.
    //
    // For small matrices it is cleaner to expand directly.  Let
    //   M(l) = T - l*C11,  with entries  mij = T[i][j] - l*C11[i][j].
    // Collect powers of l in det(M(l)).
    // -----------------------------------------------------------------------

    // We build the cubic:  a3*l^3 + a2*l^2 + a1*l + a0 = 0
    // by expanding  det(T - l*C11) symbolically in terms of l^0..l^3.
    //
    // det(M) = M00*(M11*M22 - M12*M21)
    //        - M01*(M10*M22 - M12*M20)
    //        + M02*(M10*M21 - M11*M20)
    //
    // Each Mij = T[i][j] - l*C11[i][j].  Expanding gives l^0..l^3 terms.

    // Helper: coefficient of l^k in the product of two linear expressions
    // (a0 - l*b0)*(a1 - l*b1) = a0*a1  - l*(a0*b1+a1*b0)  + l^2*b0*b1

    // We collect polynomial coefficients for each 2x2 minor, then multiply
    // by the first-row cofactors (which are also linear in l).

    // Minor (1,1): rows {1,2} cols {1,2}
    // = (T11-l*C11_11)*(T22-l*C11_22) - (T12-l*C11_12)*(T21-l*C11_21)
    double m11_0 = T[1][1]*T[2][2] - T[1][2]*T[2][1];
    double m11_1 = -(T[1][1]*C11[2][2] + T[2][2]*C11[1][1]
                   - T[1][2]*C11[2][1] - T[2][1]*C11[1][2]);
    double m11_2 = C11[1][1]*C11[2][2] - C11[1][2]*C11[2][1];

    // Minor (1,2): rows {1,2} cols {0,2}
    double m12_0 = T[1][0]*T[2][2] - T[1][2]*T[2][0];
    double m12_1 = -(T[1][0]*C11[2][2] + T[2][2]*C11[1][0]
                   - T[1][2]*C11[2][0] - T[2][0]*C11[1][2]);
    double m12_2 = C11[1][0]*C11[2][2] - C11[1][2]*C11[2][0];

    // Minor (1,3): rows {1,2} cols {0,1}
    double m13_0 = T[1][0]*T[2][1] - T[1][1]*T[2][0];
    double m13_1 = -(T[1][0]*C11[2][1] + T[2][1]*C11[1][0]
                   - T[1][1]*C11[2][0] - T[2][0]*C11[1][1]);
    double m13_2 = C11[1][0]*C11[2][1] - C11[1][1]*C11[2][0];

    // Now det(T - l*C11) = (T00 - l*C11_00)*[m11] - (T01 - l*C11_01)*[m12]
    //                    + (T02 - l*C11_02)*[m13]
    // Collect l^0, l^1, l^2, l^3:
    double a0 =  T[0][0]*m11_0 - T[0][1]*m12_0 + T[0][2]*m13_0;
    double a1 =  T[0][0]*m11_1 - T[0][1]*m12_1 + T[0][2]*m13_1
               - C11[0][0]*m11_0 + C11[0][1]*m12_0 - C11[0][2]*m13_0;
    double a2 =  T[0][0]*m11_2 - T[0][1]*m12_2 + T[0][2]*m13_2
               - C11[0][0]*m11_1 + C11[0][1]*m12_1 - C11[0][2]*m13_1;
    double a3 = -C11[0][0]*m11_2 + C11[0][1]*m12_2 - C11[0][2]*m13_2;

    if (std::fabs(a3) < 1e-14)
    {
        std::cout << "fitzgibbonEigenvector: leading coefficient is zero.\n";
        return false;
    }

    // Normalise to monic:  l^3 + (a2/a3)*l^2 + (a1/a3)*l + (a0/a3) = 0
    double b2 = a2 / a3;
    double b1 = a1 / a3;
    double b0 = a0 / a3;

    // Depress the cubic:  substitute l = t - b2/3
    // Result:  t^3 + p*t + q = 0
    double shift = b2 / 3.0;
    double p = b1 - b2 * b2 / 3.0;
    double q = b0 - b1 * b2 / 3.0 + 2.0 * b2 * b2 * b2 / 27.0;

    double r0, r1, r2;
    solveCubicDepressed(p, q, r0, r1, r2);

    // Shift roots back.
    double roots[3] = { r0 + shift, r1 + shift, r2 + shift };

    // -----------------------------------------------------------------------
    // For each root, find the null vector of (T - lambda*C11) and test the
    // ellipse selection criterion  v1' * C11 * v1 > 0.
    // -----------------------------------------------------------------------
    const double CRIT_EPSILON = 1e-8;

    for (int k = 0; k < 3; ++k)
    {
        // Form  (T - lambda * C11)
        double pencil[3][3];
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j)
                pencil[i][j] = T[i][j] - roots[k] * C11[i][j];

        double candidate[3];
        if (!nullVector3x3(pencil, candidate))
            continue;

        // Evaluate  v1' * C11 * v1
        double crit = 0.0;
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j)
                crit += candidate[i] * C11[i][j] * candidate[j];

        if (crit > CRIT_EPSILON)
        {
            v1[0] = candidate[0];
            v1[1] = candidate[1];
            v1[2] = candidate[2];
            return true;
        }
    }

    std::cout << "fitzgibbonEigenvector: no ellipse-type eigenvector found.\n";
    return false;
}

// ---------------------------------------------------------------------------
// fitEllipse
//
// Fitzgibbon (1999) direct least-squares ellipse fit.
//
// The general conic  Ax^2 + Bxy + Cy^2 + Dx + Ey + F = 0  is an ellipse
// when  4AC - B^2 > 0.  Fitzgibbon enforces the constraint  4AC - B^2 = 1
// during the fit so the solution is guaranteed to be an ellipse.
//
// The 6-coefficient vector v = [A B C D E F]' satisfies the generalised
// eigenproblem  S*v = lambda*C*v  where:
//   S = D'D  (scatter matrix, D is the N x 6 design matrix)
//   C = constraint matrix encoding 4AC - B^2 = 1
//
// The constraint matrix C partitions into 3x3 blocks:
//   C = [ C11  0 ]    C11 = [ 0  0  2 ]   C22 = 0
//       [  0   0 ]          [ 0 -1  0 ]
//                           [ 2  0  0 ]
//
// Because C22 = 0, the lower block of S*v = lambda*C*v gives
//   S21*v1 + S22*v2 = 0  =>  v2 = -S22^{-1} * S21 * v1
//
// Substituting into the upper block reduces to the 3x3 generalised problem
//   T * v1 = lambda * C11 * v1
// where  T = S11 - S12 * S22^{-1} * S21  (the Schur complement of S22).
//
// All coordinates are centred and scaled for numerical stability before
// forming S.  After solving, conic coefficients are transformed back to
// pixel space and converted to the geometric parameters (centre, semi-axes,
// tilt angle) needed for drawing.
// ---------------------------------------------------------------------------
bool MyCanvas::fitEllipse()
{
    // ------------------------------------------------------------------
    // Collect selected pixel-space coordinates.
    // ------------------------------------------------------------------
    std::vector<double> xs, ys;
    for (int row = 0; row < GRID_ROWS; ++row)
        for (int col = 0; col < GRID_COLS; ++col)
            if (_p2Selected[row][col])
            {
                float px, py;
                gridToPixel(col, row, px, py);
                xs.push_back(static_cast<double>(px));
                ys.push_back(static_cast<double>(py));
            }

    const int N = static_cast<int>(xs.size());
    if (N < 5)
    {
        std::cout << "fitEllipse: need at least 5 points (have " << N << ").\n";
        return false;
    }

    // ------------------------------------------------------------------
    // Centre and scale for numerical stability.
    // ------------------------------------------------------------------
    double cx = 0.0, cy = 0.0;
    for (int i = 0; i < N; ++i) { cx += xs[i]; cy += ys[i]; }
    cx /= N; cy /= N;

    double scale = 0.0;
    for (int i = 0; i < N; ++i)
    {
        double dx = xs[i] - cx, dy = ys[i] - cy;
        scale += std::sqrt(dx*dx + dy*dy);
    }
    scale /= N;

    if (scale < 1e-10)
    {
        std::cout << "fitEllipse: points are coincident.\n";
        return false;
    }

    std::vector<double> xn(N), yn(N);
    for (int i = 0; i < N; ++i)
    {
        xn[i] = (xs[i] - cx) / scale;
        yn[i] = (ys[i] - cy) / scale;
    }

    // ------------------------------------------------------------------
    // Build the 6x6 scatter matrix  S = D'D  where each row of D is
    //   [x^2, xy, y^2, x, y, 1]
    // S is symmetric, so we only compute the upper triangle and mirror.
    // ------------------------------------------------------------------
    double S[6][6];
    memset(S, 0, sizeof(S));

    for (int i = 0; i < N; ++i)
    {
        double x = xn[i], y = yn[i];
        double d[6] = { x*x, x*y, y*y, x, y, 1.0 };

        for (int r = 0; r < 6; ++r)
            for (int c = r; c < 6; ++c)
                S[r][c] += d[r] * d[c];
    }
    // Mirror lower triangle.
    for (int r = 1; r < 6; ++r)
        for (int c = 0; c < r; ++c)
            S[r][c] = S[c][r];

    // ------------------------------------------------------------------
    // Partition S into 3x3 blocks:
    //   S = [ S11  S12 ]
    //       [ S21  S22 ]
    // ------------------------------------------------------------------
    double S11[3][3], S12[3][3], S21[3][3], S22[3][3];
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
        {
            S11[i][j] = S[i][j];
            S12[i][j] = S[i][j+3];
            S21[i][j] = S[i+3][j];
            S22[i][j] = S[i+3][j+3];
        }

    // ------------------------------------------------------------------
    // Invert S22 (3x3) using Gaussian elimination.
    // S22 involves only linear and constant terms [x, y, 1], so it is
    // generally well-conditioned for non-degenerate point sets.
    // ------------------------------------------------------------------
    double S22inv[3][3];
    {
        // Augmented matrix [S22 | I]
        double aug[3][6];
        for (int i = 0; i < 3; ++i)
        {
            for (int j = 0; j < 3; ++j) aug[i][j]   = S22[i][j];
            for (int j = 0; j < 3; ++j) aug[i][j+3] = (i == j) ? 1.0 : 0.0;
        }

        for (int col = 0; col < 3; ++col)
        {
            // Partial pivot.
            int    pRow = col;
            double pVal = std::fabs(aug[col][col]);
            for (int row = col + 1; row < 3; ++row)
                if (std::fabs(aug[row][col]) > pVal)
                    { pVal = std::fabs(aug[row][col]); pRow = row; }

            if (pVal < 1e-12)
            {
                std::cout << "fitEllipse: S22 is singular (points degenerate).\n";
                return false;
            }
            if (pRow != col)
                for (int j = 0; j < 6; ++j) std::swap(aug[col][j], aug[pRow][j]);

            double inv = 1.0 / aug[col][col];
            for (int j = 0; j < 6; ++j) aug[col][j] *= inv;

            for (int row = 0; row < 3; ++row)
                if (row != col)
                {
                    double f = aug[row][col];
                    for (int j = 0; j < 6; ++j) aug[row][j] -= f * aug[col][j];
                }
        }

        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j)
                S22inv[i][j] = aug[i][j+3];
    }

    // ------------------------------------------------------------------
    // Compute the Schur complement  T = S11 - S12 * S22^{-1} * S21.
    // T is the 3x3 reduced matrix for the constrained eigenproblem.
    // ------------------------------------------------------------------
    double T[3][3];
    {
        // tmp = S12 * S22inv  (3x3)
        double tmp[3][3];
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j)
            {
                tmp[i][j] = 0.0;
                for (int k = 0; k < 3; ++k)
                    tmp[i][j] += S12[i][k] * S22inv[k][j];
            }

        // T = S11 - tmp * S21  (3x3)
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j)
            {
                T[i][j] = S11[i][j];
                for (int k = 0; k < 3; ++k)
                    T[i][j] -= tmp[i][k] * S21[k][j];
            }
    }

    // ------------------------------------------------------------------
    // The constraint matrix C11 for the quadratic terms.
    // Encodes  4AC - B^2 = 1:
    //   C11 = [ 0   0   2 ]
    //         [ 0  -1   0 ]
    //         [ 2   0   0 ]
    // ------------------------------------------------------------------
    double C11[3][3] =
    {
        { 0.0,  0.0,  2.0 },
        { 0.0, -1.0,  0.0 },
        { 2.0,  0.0,  0.0 }
    };

    // ------------------------------------------------------------------
    // Find the eigenvector v1 of  T * v1 = lambda * C11 * v1  that
    // satisfies v1' * C11 * v1 > 0  (the ellipse solution).
    // ------------------------------------------------------------------
    double v1[3];
    if (!fitzgibbonEigenvector(T, C11, v1))
        return false;

    // ------------------------------------------------------------------
    // Recover the full 6-vector:  v2 = -S22^{-1} * S21 * v1
    // ------------------------------------------------------------------
    double v2[3];
    for (int i = 0; i < 3; ++i)
    {
        double t = 0.0;
        for (int j = 0; j < 3; ++j)
            for (int k = 0; k < 3; ++k)
                t += S22inv[i][j] * S21[j][k] * v1[k];
        v2[i] = -t;
    }

    // Conic coefficients in normalised coordinates.
    // v = [A, B, C, D, E, F]
    double An = v1[0], Bn = v1[1], Cn = v1[2];
    double Dn = v2[0], En = v2[1], Fn = v2[2];

    // Verify ellipse condition in normalised space.
    if (4.0 * An * Cn - Bn * Bn <= 0.0)
    {
        std::cout << "fitEllipse: result is not an ellipse (4AC-B^2 <= 0).\n";
        return false;
    }

    // ------------------------------------------------------------------
    // Transform conic coefficients from normalised back to pixel space.
    //
    // The normalisation was:  xn = (x - cx) / s,  yn = (y - cy) / s
    // i.e.  x = xn*s + cx,  y = yn*s + cy.
    //
    // Substituting into  An*xn^2 + Bn*xn*yn + Cn*yn^2 + Dn*xn + En*yn + Fn = 0
    // and collecting by pixel coordinates gives the pixel-space coefficients.
    // ------------------------------------------------------------------
    double s = scale;
    double A = An / (s * s);
    double B = Bn / (s * s);
    double C = Cn / (s * s);
    double D = (Dn - 2.0 * An * cx / s - Bn * cy / s) / s;
    double E = (En - 2.0 * Cn * cy / s - Bn * cx / s) / s;
    double F = An * cx * cx / (s * s) + Bn * cx * cy / (s * s)
             + Cn * cy * cy / (s * s)
             - Dn * cx / s - En * cy / s + Fn;

    // ------------------------------------------------------------------
    // Convert pixel-space conic coefficients to geometric form.
    //
    // The ellipse  Ax^2 + Bxy + Cy^2 + Dx + Ey + F = 0  has its centre at:
    //   x0 = (BE - 2CD) / (4AC - B^2)
    //   y0 = (BD - 2AE) / (4AC - B^2)
    //
    // The shape matrix  Q = [ A    B/2 ]
    //                       [ B/2   C  ]
    // has two positive eigenvalues (since the conic is an ellipse).
    //
    // Semi-axis lengths come from evaluating the conic at its centre:
    //   F' = Ax0^2 + Bx0y0 + Cy0^2 + Dx0 + Ey0 + F   (always negative)
    //   semi-axis for eigenvalue λ:  sqrt(-F' / λ)
    //
    // The major axis (longer) corresponds to the SMALLER eigenvalue λ₁,
    // and the rotation angle is the angle of λ₁'s eigenvector.
    //
    // Eigenvalues of the 2x2 symmetric matrix Q:
    //   λ₁ = (A+C)/2 - sqrt(((A-C)/2)^2 + (B/2)^2)   (smaller)
    //   λ₂ = (A+C)/2 + sqrt(((A-C)/2)^2 + (B/2)^2)   (larger)
    //
    // Eigenvector of λ₁:  v = [ B/2,  λ₁ - A ]  (from first row of Q-λ₁I)
    //   angle = atan2(λ₁ - A, B/2)
    //
    // This angle is in Canvas Y-down pixel space.  drawEllipse() negates it
    // when mapping to OpenGL Y-up space.
    // ------------------------------------------------------------------
    double denom = 4.0 * A * C - B * B;
    if (std::fabs(denom) < 1e-12)
    {
        std::cout << "fitEllipse: degenerate conic in pixel space.\n";
        return false;
    }

    double x0 = (B * E - 2.0 * C * D) / denom;
    double y0 = (B * D - 2.0 * A * E) / denom;

    // Value of the conic polynomial at its own centre (must be negative).
    double Fp = A*x0*x0 + B*x0*y0 + C*y0*y0 + D*x0 + E*y0 + F;

    // Eigenvalues of the 2x2 shape matrix Q.
    double halfTrace = (A + C) * 0.5;
    double spread    = std::sqrt(std::max(0.0, ((A - C) * 0.5) * ((A - C) * 0.5)
                                             + (B * 0.5) * (B * 0.5)));
    double lam1 = halfTrace - spread;   // smaller eigenvalue → major axis
    double lam2 = halfTrace + spread;   // larger  eigenvalue → minor axis

    if (std::fabs(lam1) < 1e-12 || std::fabs(lam2) < 1e-12)
    {
        std::cout << "fitEllipse: shape matrix has a zero eigenvalue.\n";
        return false;
    }

    double a2 = -Fp / lam1;   // major semi-axis squared
    double b2 = -Fp / lam2;   // minor semi-axis squared

    if (a2 <= 0.0 || b2 <= 0.0)
    {
        std::cout << "fitEllipse: semi-axis squared is non-positive"
                  << "  (a2=" << a2 << "  b2=" << b2
                  << "  Fp=" << Fp
                  << "  lam1=" << lam1 << "  lam2=" << lam2 << ").\n";
        return false;
    }

    // Angle of the eigenvector belonging to lam1 (the major axis).
    // From the first row of (Q - lam1*I)*v = 0:
    //   (A - lam1)*v0 + (B/2)*v1 = 0
    // A non-zero solution is  v = [ B/2,  lam1 - A ].
    // atan2(lam1 - A, B/2) gives the angle measured from the X axis.
    //
    // Special case: if B/2 and (lam1-A) are both near zero the ellipse is
    // axis-aligned; atan2(0,0) is implementation-defined so we default to 0.
    double angleRad = 0.0;
    if (std::fabs(B * 0.5) > 1e-12 || std::fabs(lam1 - A) > 1e-12)
        angleRad = std::atan2(lam1 - A, B * 0.5);

    _p2EllipseCx    = static_cast<float>(x0);
    _p2EllipseCy    = static_cast<float>(y0);
    _p2EllipseA     = static_cast<float>(std::sqrt(a2));
    _p2EllipseB     = static_cast<float>(std::sqrt(b2));
    _p2EllipseAngle = static_cast<float>(angleRad);

    return true;
}

// ---------------------------------------------------------------------------
// drawEllipse
//
// Renders the fitted ellipse as a continuous green outline using GL_LINE_LOOP,
// matching the same technique used by Canvas::drawCircle.
//
// The parametric equations (before the Canvas Y-flip) are:
//   x(t) = cx + a*cos(t)*cos(theta) - b*sin(t)*sin(theta)
//   y(t) = cy + a*cos(t)*sin(theta) + b*sin(t)*cos(theta)
//
// Canvas uses an upper-left Y-down convention in public APIs but OpenGL
// uses Y-up internally (gluOrtho2D origin is bottom-left).  The flip
// cy -> _height - cy is applied here, exactly as Canvas::drawPoint does.
// ---------------------------------------------------------------------------
void MyCanvas::drawEllipse()
{
    static const int   NUM_SEGMENTS = 180;
    static const float TWO_PI = 2.0f * 3.14159265358979323846f;

    const float cx    = _p2EllipseCx;
    const float cy    = static_cast<float>(_height) - _p2EllipseCy;
    const float a     = _p2EllipseA;
    const float b     = _p2EllipseB;
    // The tilt angle was computed in Canvas Y-down space.  After flipping
    // Y to OpenGL Y-up, a clockwise rotation becomes counter-clockwise, so
    // the angle must be negated to preserve the correct orientation.
    const float theta = -_p2EllipseAngle;

    const float cosT = std::cosf(theta);
    const float sinT = std::sinf(theta);

    glColor3ub(COLOR_GREEN.r, COLOR_GREEN.g, COLOR_GREEN.b);
    glBegin(GL_LINE_LOOP);
    for (int i = 0; i < NUM_SEGMENTS; ++i)
    {
        float t  = TWO_PI * i / NUM_SEGMENTS;
        float ct = std::cosf(t);
        float st = std::sinf(t);

        // Rotate the parametric point by the ellipse tilt angle.
        float ex = cx + a * ct * cosT - b * st * sinT;
        float ey = cy + a * ct * sinT + b * st * cosT;

        glVertex2f(ex + 0.5f, ey + 0.5f);
    }
    glEnd();
}

// ===========================================================================
// Canvas overrides
// ===========================================================================

// ---------------------------------------------------------------------------
// updateWindowTitle
//
// Writes the active mode and its key bindings into the GLUT window title so
// the user always knows which problem is running and how to switch.
// ---------------------------------------------------------------------------
void MyCanvas::updateWindowTitle() const
{
    if (_mode == AppMode::Problem1)
        glutSetWindowTitle("Problem 1: Click+Drag to draw circle | Press '2' for Problem 2");
    else
        glutSetWindowTitle("Problem 2: Click points to toggle | G=Circle  E=Ellipse  C=Clear | Press '1' for Problem 1");
}

void MyCanvas::display()
{
    // Keep the title bar in sync with the active mode on every frame.
    // glutSetWindowTitle is cheap and idempotent; calling it here guarantees
    // the title is correct even on the very first paint before any key press.
    updateWindowTitle();

    clear();

    if (_mode == AppMode::Problem1)
        drawProblem1();
    else
        drawProblem2();

    swapBuffers();
}

// ---------------------------------------------------------------------------
// onMouseButton
// ---------------------------------------------------------------------------
void MyCanvas::onMouseButton(int button, int state, int x, int y)
{
    if (button != GLUT_LEFT_BUTTON)
        return;

    if (_mode == AppMode::Problem1)
    {
        if (state == GLUT_DOWN)
        {
            // Begin a new drag: reset any previous state and record center.
            memset(_p1Selected, 0, sizeof(_p1Selected));
            _p1Dragging = true;
            _p1CenterX  = static_cast<float>(x);
            _p1CenterY  = static_cast<float>(y);
            _p1Radius   = 0.0f;
        }
        else if (state == GLUT_UP && _p1Dragging)
        {
            // Finalise: update radius then select the nearest grid points.
            const float dx = x - _p1CenterX;
            const float dy = y - _p1CenterY;
            _p1Radius   = std::sqrtf(dx * dx + dy * dy);
            _p1Dragging = false;
            selectGridPoints();
        }
    }
    else // Problem 2
    {
        if (state == GLUT_DOWN)
        {
            // Toggle the grid cell the user clicked on.
            const int col = static_cast<int>(x / cellWidth());
            const int row = static_cast<int>(y / cellHeight());

            if (col >= 0 && col < GRID_COLS && row >= 0 && row < GRID_ROWS)
            {
                _p2Selected[row][col] = !_p2Selected[row][col];
                // Invalidate any existing fits when the selection changes.
                _p2FitValid     = false;
                _p2EllipseValid = false;
            }
        }
    }

    refresh();
}

// ---------------------------------------------------------------------------
// onMouseMotion  (called while left button is held)
// ---------------------------------------------------------------------------
void MyCanvas::onMouseMotion(int x, int y)
{
    if (_mode == AppMode::Problem1 && _p1Dragging)
    {
        // Update the circle radius from the current drag position.
        const float dx = x - _p1CenterX;
        const float dy = y - _p1CenterY;
        _p1Radius = std::sqrtf(dx * dx + dy * dy);
        refresh();
    }
}

// ---------------------------------------------------------------------------
// onKeyboard
// ---------------------------------------------------------------------------
void MyCanvas::onKeyboard(unsigned char key, int x, int y)
{
    switch (key)
    {
    // ---- Mode switching ------------------------------------------------
    case '1':
        _mode = AppMode::Problem1;
        // Reset Problem 1 state so we start clean.
        _p1Dragging = false;
        _p1Radius   = 0.0f;
        memset(_p1Selected, 0, sizeof(_p1Selected));
        updateWindowTitle();
        break;

    case '2':
        _mode = AppMode::Problem2;
        updateWindowTitle();
        break;

    // ---- Problem 2 controls --------------------------------------------
    case 'g':
    case 'G':
        if (_mode == AppMode::Problem2)
        {
            _p2FitValid = fitCircle();
        }
        break;

    case 'e':
    case 'E':
        if (_mode == AppMode::Problem2)
        {
            _p2EllipseValid = fitEllipse();
        }
        break;

    case 'c':
    case 'C':
        if (_mode == AppMode::Problem2)
        {
            memset(_p2Selected, 0, sizeof(_p2Selected));
            _p2FitValid     = false;
            _p2EllipseValid = false;
        }
        break;

    // ---- Application ---------------------------------------------------
    case 27: // ESC
        exit(0);
        break;

    default:
        break;
    }

    refresh();
}
