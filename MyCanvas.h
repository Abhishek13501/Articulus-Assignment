#ifndef MyCanvas_h
#define MyCanvas_h

#include "Canvas.h"
#include <vector>

// ---------------------------------------------------------------------------
// AppMode selects which problem is active.
// Press '1' to switch to Problem 1 (circle rasterization via mouse drag).
// Press '2' to switch to Problem 2 (best-fit circle via point selection).
// ---------------------------------------------------------------------------
enum class AppMode
{
    Problem1,
    Problem2
};

// ---------------------------------------------------------------------------
// MyCanvas implements both assignment problems inside the existing Canvas
// framework.  All state for each problem is kept in clearly named members
// so the display() and input handlers remain easy to follow.
// ---------------------------------------------------------------------------
class MyCanvas : public Canvas
{
public:
    MyCanvas();
    virtual ~MyCanvas();

    // Canvas overrides
    void display()                                          override;
    void onKeyboard(unsigned char key, int x, int y)       override;
    void onMouseButton(int button, int state, int x, int y) override;
    void onMouseMotion(int x, int y)                        override;

private:
    //! Update the window title to reflect the active mode and available keys.
    void updateWindowTitle() const;
    // -----------------------------------------------------------------------
    // Shared grid constants
    // -----------------------------------------------------------------------
    static const int   GRID_COLS    = 20;   // number of columns
    static const int   GRID_ROWS    = 20;   // number of rows

    // -----------------------------------------------------------------------
    // Shared helpers
    // -----------------------------------------------------------------------

    //! Convert pixel coordinates (px, py) to the floating-point grid column
    //! and row they fall nearest to.  Results are not clamped.
    void  pixelToGrid(float px, float py, float& col, float& row) const;

    //! Return the pixel-space center of grid cell (col, row).
    void  gridToPixel(int col, int row, float& px, float& py) const;

    //! Return the horizontal size in pixels of one grid cell.
    float cellWidth() const;

    //! Return the vertical size in pixels of one grid cell.
    float cellHeight() const;

    //! Draw the 20x20 grid.  Each point is drawn gray unless overridden by
    //! the caller-supplied highlight table.
    void drawGrid();

    // -----------------------------------------------------------------------
    // Active mode
    // -----------------------------------------------------------------------
    AppMode _mode;

    // -----------------------------------------------------------------------
    // Problem 1 state  -  circle rasterization
    // -----------------------------------------------------------------------

    bool  _p1Dragging;      // true while the left button is held down
    float _p1CenterX;       // circle center X in pixel space (exact, not snapped)
    float _p1CenterY;       // circle center Y in pixel space
    float _p1Radius;        // circle radius in pixels

    // Grid points that have been selected as nearest neighbours of the circle.
    // Index = row * GRID_COLS + col.
    bool  _p1Selected[GRID_ROWS][GRID_COLS];

    // Inner and outer radii (pixels) computed from the selected points.
    float _p1InnerRadius;
    float _p1OuterRadius;

    //! Select grid points whose distance to the circle circumference is less
    //! than half a grid cell.  Fills _p1Selected and computes inner/outer radii.
    void selectGridPoints();

    //! Draw everything for Problem 1.
    void drawProblem1();

    // -----------------------------------------------------------------------
    // Problem 2 state  -  best-fit circle
    // -----------------------------------------------------------------------

    // Per-cell toggle: true = blue (selected), false = gray.
    bool _p2Selected[GRID_ROWS][GRID_COLS];

    // Result of the least-squares fit (valid only when _p2FitValid is true).
    bool  _p2FitValid;
    float _p2FitCenterX;    // fitted circle center X in pixel space
    float _p2FitCenterY;    // fitted circle center Y in pixel space
    float _p2FitRadius;     // fitted circle radius in pixels

    //! Compute the best-fit circle for all selected points using an algebraic
    //! least-squares method with coordinate centring and scaling for numerical
    //! stability.  Writes results into _p2FitCenter* and _p2FitRadius.
    //! Returns false if fewer than three non-collinear points are selected.
    bool fitCircle();

    //! Solve the 3x3 linear system M * x = b using Gaussian elimination with
    //! partial pivoting.  Returns false if the matrix is singular.
    static bool gaussianElim3x3(double M[3][3], double b[3], double x[3]);

    //! Draw everything for Problem 2.
    void drawProblem2();

    // -----------------------------------------------------------------------
    // Problem 2 extra credit  -  best-fit ellipse (Fitzgibbon 1999)
    // -----------------------------------------------------------------------

    // Flag: true when fitEllipse() produced a valid result.
    bool   _p2EllipseValid;

    // Geometric parameters of the fitted ellipse in pixel space.
    // The ellipse is centred at (_p2EllipseCx, _p2EllipseCy), has semi-axes
    // _p2EllipseA (along the principal axis) and _p2EllipseB (along the
    // conjugate axis), and is tilted by _p2EllipseAngle radians from the
    // positive X axis.
    float  _p2EllipseCx;
    float  _p2EllipseCy;
    float  _p2EllipseA;
    float  _p2EllipseB;
    float  _p2EllipseAngle;

    //! Fit an ellipse to all selected grid points using the Fitzgibbon direct
    //! least-squares method.  Requires at least 5 non-degenerate points.
    //! Returns false and prints a diagnostic if the fit fails or the result
    //! is not a valid ellipse.
    bool fitEllipse();

    //! Solve the cubic  t^3 + p*t + q = 0  (depressed form) and return all
    //! three real roots via r0, r1, r2.  Uses Cardano / trigonometric form.
    static void solveCubicDepressed(double p, double q,
                                    double& r0, double& r1, double& r2);

    //! Given the 3x3 symmetric matrix T and the 3x3 symmetric indefinite
    //! matrix C11 from the Fitzgibbon reduction, find the eigenvector of the
    //! generalised problem  T*v = lambda*C11*v  whose eigenvalue satisfies
    //! v'*C11*v > 0 (the ellipse solution).
    //! Returns false if no such eigenvector can be found.
    static bool fitzgibbonEigenvector(const double T[3][3],
                                      const double C11[3][3],
                                      double v1[3]);

    //! Compute the null vector of a near-singular 3x3 matrix by taking the
    //! cross products of all three pairs of rows and returning the longest one.
    //! Returns false if the matrix has rank less than 2.
    static bool nullVector3x3(double A[3][3], double v[3]);

    //! Draw the fitted ellipse as a continuous outline using GL_LINE_LOOP.
    void drawEllipse();

    // -----------------------------------------------------------------------
    // Colour constants (R, G, B)  kept as simple structs so magic numbers
    // do not appear in the drawing code.
    // -----------------------------------------------------------------------
    struct RGB { GLubyte r, g, b; };

    static const RGB COLOR_GRAY;        // unselected grid point
    static const RGB COLOR_BLUE;        // selected point / user circle
    static const RGB COLOR_RED;         // inner/outer bounding circles
    static const RGB COLOR_GREEN;       // best-fit ellipse
};

#endif // MyCanvas_h
