"""
HaLa Computational Geometry - Algorithms

Provides convex hull, Delaunay triangulation, Voronoi diagram, point-in-polygon,
line/segment/circle intersection, closest pair, polygon area/centroid,
point-to-line/segment distance, Sutherland-Hodgman clipping, minimum bounding
rectangle, ear-clipping triangulation, simplified boolean operations, and k-d tree.
All from scratch using only numpy.
"""

from typing import List, Optional, Tuple, Dict, Any
import numpy as np
from hala.geometry.primitives import (
    Point2D, Point3D, Line2D, Segment2D, Circle, Triangle, Polygon,
)


# ===================================================================
# convex_hull  (Andrew's monotone chain)
# ===================================================================

def convex_hull(points: List[Point2D]) -> List[Point2D]:
    """
    Compute the convex hull using Andrew's monotone chain algorithm.

    Parameters
    ----------
    points : list[Point2D]

    Returns
    -------
    list[Point2D]
        Hull vertices in counter-clockwise order.
    """
    pts = sorted(points, key=lambda p: (p.x, p.y))
    n = len(pts)
    if n < 3:
        return list(pts)

    def _cross(o: Point2D, a: Point2D, b: Point2D) -> float:
        return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x)

    # Lower hull
    lower: List[Point2D] = []
    for p in pts:
        while len(lower) >= 2 and _cross(lower[-2], lower[-1], p) <= 0:
            lower.pop()
        lower.append(p)

    # Upper hull
    upper: List[Point2D] = []
    for p in reversed(pts):
        while len(upper) >= 2 and _cross(upper[-2], upper[-1], p) <= 0:
            upper.pop()
        upper.append(p)

    return lower[:-1] + upper[:-1]


# ===================================================================
# delaunay_triangulation  (Bowyer-Watson)
# ===================================================================

def delaunay_triangulation(points: List[Point2D]) -> List[Triangle]:
    """
    Delaunay triangulation via the Bowyer-Watson algorithm.

    Parameters
    ----------
    points : list[Point2D]

    Returns
    -------
    list[Triangle]
    """
    if len(points) < 3:
        return []

    # Create a super-triangle that contains all points
    xs = [p.x for p in points]
    ys = [p.y for p in points]
    dx = max(xs) - min(xs)
    dy = max(ys) - min(ys)
    dmax = max(dx, dy)
    mid_x = (min(xs) + max(xs)) / 2
    mid_y = (min(ys) + max(ys)) / 2

    p1 = Point2D(mid_x - 20 * dmax, mid_y - dmax)
    p2 = Point2D(mid_x, mid_y + 20 * dmax)
    p3 = Point2D(mid_x + 20 * dmax, mid_y - dmax)
    super_tri = (p1, p2, p3)

    # List of triangles as tuples of 3 Point2D
    triangles = [super_tri]

    for pt in points:
        bad_triangles = []
        for tri in triangles:
            if _in_circumcircle(pt, tri[0], tri[1], tri[2]):
                bad_triangles.append(tri)

        # Find boundary polygon (edges not shared by two bad triangles)
        polygon_edges = []
        for tri in bad_triangles:
            edges = [(tri[0], tri[1]), (tri[1], tri[2]), (tri[2], tri[0])]
            for edge in edges:
                shared = False
                for other in bad_triangles:
                    if other is tri:
                        continue
                    other_edges = [(other[0], other[1]), (other[1], other[2]),
                                   (other[2], other[0])]
                    for oe in other_edges:
                        if (_pts_equal(edge[0], oe[1]) and _pts_equal(edge[1], oe[0])):
                            shared = True
                            break
                    if shared:
                        break
                if not shared:
                    polygon_edges.append(edge)

        # Remove bad triangles
        for bt in bad_triangles:
            triangles.remove(bt)

        # Create new triangles from boundary edges to the new point
        for edge in polygon_edges:
            triangles.append((edge[0], edge[1], pt))

    # Remove triangles that share vertices with the super-triangle
    super_verts = {id(p1), id(p2), id(p3)}
    result = []
    for tri in triangles:
        if (id(tri[0]) not in super_verts and
                id(tri[1]) not in super_verts and
                id(tri[2]) not in super_verts):
            result.append(Triangle(tri[0], tri[1], tri[2]))

    return result


def _pts_equal(a: Point2D, b: Point2D) -> bool:
    return abs(a.x - b.x) < 1e-10 and abs(a.y - b.y) < 1e-10


def _in_circumcircle(p: Point2D, a: Point2D, b: Point2D, c: Point2D) -> bool:
    """Check if point p is inside the circumcircle of triangle abc."""
    ax_, ay_ = a.x - p.x, a.y - p.y
    bx_, by_ = b.x - p.x, b.y - p.y
    cx_, cy_ = c.x - p.x, c.y - p.y
    det = (ax_ * ax_ + ay_ * ay_) * (bx_ * cy_ - cx_ * by_) - \
          (bx_ * bx_ + by_ * by_) * (ax_ * cy_ - cx_ * ay_) + \
          (cx_ * cx_ + cy_ * cy_) * (ax_ * by_ - bx_ * ay_)
    return det > 0


# ===================================================================
# voronoi_diagram  (from Delaunay dual)
# ===================================================================

def voronoi_diagram(points: List[Point2D]) -> Tuple[List[Point2D], List[List[int]]]:
    """
    Compute the Voronoi diagram as the dual of the Delaunay triangulation.

    Parameters
    ----------
    points : list[Point2D]

    Returns
    -------
    (vertices, regions)
        vertices: list of Voronoi vertex Point2D
        regions: list of lists of vertex indices (one per Delaunay triangle)
    """
    triangles = delaunay_triangulation(points)
    if not triangles:
        return [], []

    # Each Delaunay triangle's circumcenter is a Voronoi vertex
    vertices = []
    for tri in triangles:
        cc = tri.circumcenter()
        vertices.append(cc)

    # Build adjacency: for each input point, collect indices of
    # circumcenters of triangles that contain that point
    point_to_verts: Dict[int, List[int]] = {i: [] for i in range(len(points))}
    for ti, tri in enumerate(triangles):
        for pi, pt in enumerate(points):
            if (_pts_equal(tri.p1, pt) or _pts_equal(tri.p2, pt) or
                    _pts_equal(tri.p3, pt)):
                point_to_verts[pi].append(ti)

    # Order vertices around each point by angle
    regions = []
    for pi in range(len(points)):
        vert_indices = point_to_verts[pi]
        if len(vert_indices) < 3:
            regions.append(vert_indices)
            continue
        center = points[pi]
        vert_indices.sort(
            key=lambda vi: np.arctan2(vertices[vi].y - center.y,
                                      vertices[vi].x - center.x))
        regions.append(vert_indices)

    return vertices, regions


# ===================================================================
# point_in_polygon  (ray casting)
# ===================================================================

def point_in_polygon(point: Point2D, polygon: Polygon) -> bool:
    """
    Test if *point* is inside *polygon* using the ray-casting algorithm.
    """
    return polygon.contains_point(point)


# ===================================================================
# line_intersection
# ===================================================================

def line_intersection(line1: Line2D, line2: Line2D) -> Optional[Point2D]:
    """
    Compute the intersection of two infinite lines.

    Returns None if the lines are parallel.
    """
    d1 = line1.direction
    d2 = line2.direction
    cross = d1.cross(d2)
    if abs(cross) < 1e-12:
        return None
    dp = line2.point - line1.point
    t = dp.cross(d2) / cross
    return line1.point_at(t)


# ===================================================================
# segment_intersection
# ===================================================================

def segment_intersection(seg1: Segment2D, seg2: Segment2D) -> Optional[Point2D]:
    """
    Compute the intersection point of two line segments.

    Returns None if they do not intersect or if they overlap over a
    non-zero range and therefore do not have a unique intersection point.
    """
    tol = 1e-12
    p = seg1.p1
    r = seg1.p2 - seg1.p1
    q = seg2.p1
    s = seg2.p2 - seg2.p1

    def _point_close(a: Point2D, b: Point2D) -> bool:
        return abs(a.x - b.x) <= tol and abs(a.y - b.y) <= tol

    def _point_on_segment(point: Point2D, start: Point2D, end: Point2D) -> bool:
        cross = (end - start).cross(point - start)
        if abs(cross) > tol:
            return False
        min_x = min(start.x, end.x) - tol
        max_x = max(start.x, end.x) + tol
        min_y = min(start.y, end.y) - tol
        max_y = max(start.y, end.y) + tol
        return min_x <= point.x <= max_x and min_y <= point.y <= max_y

    def _point_from_param(origin: Point2D, direction: Point2D, t: float) -> Point2D:
        return Point2D(origin.x + t * direction.x, origin.y + t * direction.y)

    r_len_sq = r.dot(r)
    s_len_sq = s.dot(s)
    seg1_is_point = r_len_sq <= tol * tol
    seg2_is_point = s_len_sq <= tol * tol

    if seg1_is_point and seg2_is_point:
        return p if _point_close(p, q) else None
    if seg1_is_point:
        return p if _point_on_segment(p, seg2.p1, seg2.p2) else None
    if seg2_is_point:
        return q if _point_on_segment(q, seg1.p1, seg1.p2) else None

    q_minus_p = q - p
    cross = r.cross(s)
    q_minus_p_cross_r = q_minus_p.cross(r)

    if abs(cross) <= tol:
        if abs(q_minus_p_cross_r) > tol:
            return None

        t0 = q_minus_p.dot(r) / r_len_sq
        t1 = t0 + s.dot(r) / r_len_sq
        overlap_start = max(0.0, min(t0, t1))
        overlap_end = min(1.0, max(t0, t1))

        if overlap_start > overlap_end + tol:
            return None
        if abs(overlap_start - overlap_end) <= tol:
            t = min(max((overlap_start + overlap_end) * 0.5, 0.0), 1.0)
            return _point_from_param(p, r, t)

        shared_endpoints: List[Point2D] = []
        for candidate in (seg1.p1, seg1.p2, seg2.p1, seg2.p2):
            if _point_on_segment(candidate, seg1.p1, seg1.p2) and _point_on_segment(
                candidate, seg2.p1, seg2.p2
            ):
                if not any(_point_close(candidate, existing) for existing in shared_endpoints):
                    shared_endpoints.append(candidate)
        if len(shared_endpoints) == 1:
            return shared_endpoints[0]
        return None

    t = q_minus_p.cross(s) / cross
    u = q_minus_p.cross(r) / cross
    if -tol <= t <= 1.0 + tol and -tol <= u <= 1.0 + tol:
        t = min(max(t, 0.0), 1.0)
        return _point_from_param(p, r, t)
    return None


# ===================================================================
# circle_intersection
# ===================================================================

def circle_intersection(c1: Circle, c2: Circle) -> List[Point2D]:
    """
    Compute intersection points of two circles.

    Returns 0, 1, or 2 points.
    """
    d = c1.center.distance_to(c2.center)
    r1, r2 = c1.radius, c2.radius

    if d > r1 + r2 + 1e-10:
        return []  # too far apart
    if d < abs(r1 - r2) - 1e-10:
        return []  # one inside the other
    if d < 1e-12:
        return []  # concentric

    a = (r1 * r1 - r2 * r2 + d * d) / (2 * d)
    h_sq = r1 * r1 - a * a
    if h_sq < 0:
        h_sq = 0.0
    h = np.sqrt(h_sq)

    dx = c2.center.x - c1.center.x
    dy = c2.center.y - c1.center.y

    mx = c1.center.x + a * dx / d
    my = c1.center.y + a * dy / d

    if h < 1e-10:
        return [Point2D(mx, my)]

    p1 = Point2D(mx + h * dy / d, my - h * dx / d)
    p2 = Point2D(mx - h * dy / d, my + h * dx / d)
    return [p1, p2]


# ===================================================================
# closest_pair  (divide and conquer)
# ===================================================================

def closest_pair(points: List[Point2D]) -> Tuple[Optional[Point2D],
                                                   Optional[Point2D], float]:
    """
    Find the closest pair of points using divide-and-conquer.

    Returns (p1, p2, distance).
    """
    n = len(points)
    if n < 2:
        return None, None, float('inf')

    sorted_x = sorted(points, key=lambda p: (p.x, p.y))

    def _brute(pts):
        best_d = float('inf')
        best = (None, None)
        for i in range(len(pts)):
            for j in range(i + 1, len(pts)):
                d = pts[i].distance_to(pts[j])
                if d < best_d:
                    best_d = d
                    best = (pts[i], pts[j])
        return best[0], best[1], best_d

    def _rec(pts):
        if len(pts) <= 3:
            return _brute(pts)

        mid = len(pts) // 2
        mid_x = pts[mid].x

        p1l, p2l, dl = _rec(pts[:mid])
        p1r, p2r, dr = _rec(pts[mid:])

        if dl < dr:
            best_p1, best_p2, best_d = p1l, p2l, dl
        else:
            best_p1, best_p2, best_d = p1r, p2r, dr

        strip = [p for p in pts if abs(p.x - mid_x) < best_d]
        strip.sort(key=lambda p: p.y)

        for i in range(len(strip)):
            for j in range(i + 1, min(i + 7, len(strip))):
                d = strip[i].distance_to(strip[j])
                if d < best_d:
                    best_d = d
                    best_p1, best_p2 = strip[i], strip[j]

        return best_p1, best_p2, best_d

    return _rec(sorted_x)


# ===================================================================
# polygon_area  (shoelace)
# ===================================================================

def polygon_area(vertices: List[Point2D]) -> float:
    """Compute polygon area using the shoelace formula."""
    return Polygon(vertices).area()


# ===================================================================
# polygon_centroid
# ===================================================================

def polygon_centroid(vertices: List[Point2D]) -> Point2D:
    """Compute the centroid of a polygon."""
    return Polygon(vertices).centroid()


# ===================================================================
# point_to_line_distance
# ===================================================================

def point_to_line_distance(point: Point2D, line: Line2D) -> float:
    """Shortest distance from *point* to an infinite *line*."""
    return line.distance_to_point(point)


# ===================================================================
# point_to_segment_distance
# ===================================================================

def point_to_segment_distance(point: Point2D, segment: Segment2D) -> float:
    """Shortest distance from *point* to a line *segment*."""
    return segment.distance_to_point(point)


# ===================================================================
# polygon_clip  (Sutherland-Hodgman)
# ===================================================================

def polygon_clip(subject: Polygon, clip: Polygon) -> Optional[Polygon]:
    """
    Clip *subject* polygon against a convex *clip* polygon using the
    Sutherland-Hodgman algorithm.

    Parameters
    ----------
    subject : Polygon
    clip : Polygon  (must be convex)

    Returns
    -------
    Polygon or None
    """
    output = list(subject.vertices)

    for i in range(clip.n_vertices):
        if not output:
            return None

        edge_start = clip.vertices[i]
        edge_end = clip.vertices[(i + 1) % clip.n_vertices]

        input_list = output
        output = []

        def _inside(p: Point2D) -> bool:
            return ((edge_end.x - edge_start.x) * (p.y - edge_start.y) -
                    (edge_end.y - edge_start.y) * (p.x - edge_start.x)) >= 0

        def _intersect(p1: Point2D, p2: Point2D) -> Point2D:
            dc = Point2D(edge_start.x - edge_end.x, edge_start.y - edge_end.y)
            dp = Point2D(p1.x - p2.x, p1.y - p2.y)
            n1 = (edge_start.x - p1.x) * dc.y - (edge_start.y - p1.y) * dc.x
            n2 = dp.x * dc.y - dp.y * dc.x
            if abs(n2) < 1e-12:
                return p1
            t = n1 / n2
            return Point2D(p1.x + t * dp.x, p1.y + t * dp.y)

        for j in range(len(input_list)):
            current = input_list[j]
            next_pt = input_list[(j + 1) % len(input_list)]

            if _inside(current):
                if _inside(next_pt):
                    output.append(next_pt)
                else:
                    output.append(_intersect(current, next_pt))
            elif _inside(next_pt):
                output.append(_intersect(current, next_pt))
                output.append(next_pt)

    if not output:
        return None
    return Polygon(output)


# ===================================================================
# minimum_bounding_rectangle  (rotating calipers)
# ===================================================================

def minimum_bounding_rectangle(points: List[Point2D]) -> Tuple[Point2D, float, float, float]:
    """
    Compute the minimum-area bounding rectangle using rotating calipers.

    Returns (center, width, height, angle_radians).
    """
    hull = convex_hull(points)
    n = len(hull)

    if n == 0:
        return Point2D(0, 0), 0.0, 0.0, 0.0
    if n == 1:
        return hull[0], 0.0, 0.0, 0.0
    if n == 2:
        cx = (hull[0].x + hull[1].x) / 2
        cy = (hull[0].y + hull[1].y) / 2
        d = hull[0].distance_to(hull[1])
        angle = np.arctan2(hull[1].y - hull[0].y, hull[1].x - hull[0].x)
        return Point2D(cx, cy), d, 0.0, float(angle)

    min_area = float('inf')
    best = (Point2D(0, 0), 0.0, 0.0, 0.0)

    for i in range(n):
        edge = hull[(i + 1) % n] - hull[i]
        angle = np.arctan2(edge.y, edge.x)
        ca, sa = np.cos(-angle), np.sin(-angle)

        rot_x = [ca * p.x - sa * p.y for p in hull]
        rot_y = [sa * p.x + ca * p.y for p in hull]

        min_x, max_x = min(rot_x), max(rot_x)
        min_y, max_y = min(rot_y), max(rot_y)

        w = max_x - min_x
        h = max_y - min_y
        area = w * h

        if area < min_area:
            min_area = area
            cx_r = (min_x + max_x) / 2
            cy_r = (min_y + max_y) / 2
            # Rotate center back
            ca2, sa2 = np.cos(angle), np.sin(angle)
            cx = ca2 * cx_r - sa2 * cy_r
            cy = sa2 * cx_r + ca2 * cy_r
            best = (Point2D(float(cx), float(cy)), float(w), float(h), float(angle))

    return best


# ===================================================================
# triangulate_polygon  (ear clipping)
# ===================================================================

def triangulate_polygon(vertices: List[Point2D]) -> List[Triangle]:
    """
    Triangulate a simple polygon using the ear-clipping method.

    Parameters
    ----------
    vertices : list[Point2D]

    Returns
    -------
    list[Triangle]
    """
    if len(vertices) < 3:
        return []

    # Ensure counter-clockwise winding
    poly = Polygon(vertices)
    verts = list(vertices)
    if poly.signed_area() < 0:
        verts = list(reversed(verts))

    indices = list(range(len(verts)))
    triangles: List[Triangle] = []

    def _is_ear(prev_i: int, curr_i: int, next_i: int) -> bool:
        a, b, c = verts[prev_i], verts[curr_i], verts[next_i]
        # Must be convex
        if (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x) <= 0:
            return False
        tri = Triangle(a, b, c)
        for idx in indices:
            if idx in (prev_i, curr_i, next_i):
                continue
            if tri.contains_point(verts[idx]):
                return False
        return True

    while len(indices) > 3:
        ear_found = False
        n = len(indices)
        for i in range(n):
            prev_i = indices[(i - 1) % n]
            curr_i = indices[i]
            next_i = indices[(i + 1) % n]
            if _is_ear(prev_i, curr_i, next_i):
                triangles.append(Triangle(verts[prev_i], verts[curr_i], verts[next_i]))
                indices.pop(i)
                ear_found = True
                break
        if not ear_found:
            break

    if len(indices) == 3:
        triangles.append(Triangle(verts[indices[0]], verts[indices[1]], verts[indices[2]]))

    return triangles


# ===================================================================
# boolean_operations  (simplified, convex polygons only)
# ===================================================================

def boolean_operations(poly1: Polygon, poly2: Polygon,
                       operation: str = 'intersection') -> Optional[Polygon]:
    """
    Simplified boolean operations on polygons.

    Parameters
    ----------
    poly1, poly2 : Polygon
    operation : str
        ``'intersection'``, ``'union'``, or ``'difference'``.

    Returns
    -------
    Polygon or None

    Notes
    -----
    Intersection uses Sutherland-Hodgman (requires poly2 convex).
    Union and difference are approximated via vertex merging.
    """
    if operation == 'intersection':
        return polygon_clip(poly1, poly2)

    elif operation == 'union':
        # Simplified: collect all vertices from both polygons that are NOT
        # inside the other, plus intersection boundary points.
        pts = []
        for v in poly1.vertices:
            if not poly2.contains_point(v):
                pts.append(v)
        for v in poly2.vertices:
            if not poly1.contains_point(v):
                pts.append(v)
        # Add intersection points of edges
        for i in range(poly1.n_vertices):
            s1 = Segment2D(poly1.vertices[i],
                           poly1.vertices[(i + 1) % poly1.n_vertices])
            for j in range(poly2.n_vertices):
                s2 = Segment2D(poly2.vertices[j],
                               poly2.vertices[(j + 1) % poly2.n_vertices])
                ip = segment_intersection(s1, s2)
                if ip is not None:
                    pts.append(ip)
        if len(pts) < 3:
            return None
        return Polygon(convex_hull(pts))

    elif operation == 'difference':
        # Simplified: vertices of poly1 not inside poly2 + boundary
        pts = []
        for v in poly1.vertices:
            if not poly2.contains_point(v):
                pts.append(v)
        for i in range(poly1.n_vertices):
            s1 = Segment2D(poly1.vertices[i],
                           poly1.vertices[(i + 1) % poly1.n_vertices])
            for j in range(poly2.n_vertices):
                s2 = Segment2D(poly2.vertices[j],
                               poly2.vertices[(j + 1) % poly2.n_vertices])
                ip = segment_intersection(s1, s2)
                if ip is not None:
                    pts.append(ip)
        if len(pts) < 3:
            return None
        return Polygon(convex_hull(pts))

    else:
        raise ValueError(f"Unknown operation: {operation}")


# ===================================================================
# kdtree  (k-d tree for nearest-neighbor queries)
# ===================================================================

class _KDNode:
    """Internal k-d tree node."""
    __slots__ = ('point', 'left', 'right', 'axis')

    def __init__(self, point: np.ndarray, left: Optional['_KDNode'],
                 right: Optional['_KDNode'], axis: int):
        self.point = point
        self.left = left
        self.right = right
        self.axis = axis


class KDTree:
    """
    k-d tree for efficient nearest-neighbor queries in 2-D or higher.

    Examples
    --------
    >>> pts = [Point2D(1, 2), Point2D(3, 4), Point2D(5, 1)]
    >>> tree = kdtree(pts)
    >>> tree.nearest(Point2D(2, 3))
    """

    def __init__(self, root: Optional[_KDNode], k: int):
        self._root = root
        self._k = k

    def nearest(self, query: Point2D, n: int = 1) -> List[Tuple[Point2D, float]]:
        """
        Find the *n* nearest neighbors to *query*.

        Returns list of (Point2D, distance) sorted by distance.
        """
        q = np.array([query.x, query.y])
        best: List[Tuple[float, np.ndarray]] = []

        def _search(node: Optional[_KDNode]):
            if node is None:
                return
            dist = float(np.linalg.norm(node.point - q))
            if len(best) < n:
                best.append((dist, node.point))
                best.sort(key=lambda x: x[0])
            elif dist < best[-1][0]:
                best[-1] = (dist, node.point)
                best.sort(key=lambda x: x[0])

            axis = node.axis
            diff = q[axis] - node.point[axis]

            if diff <= 0:
                first, second = node.left, node.right
            else:
                first, second = node.right, node.left

            _search(first)
            if len(best) < n or abs(diff) < best[-1][0]:
                _search(second)

        _search(self._root)
        return [(Point2D(float(pt[0]), float(pt[1])), d) for d, pt in best]

    def nearest_point(self, query: Point2D) -> Optional[Point2D]:
        """Return the single nearest point."""
        result = self.nearest(query, 1)
        return result[0][0] if result else None


def kdtree(points: List[Point2D]) -> KDTree:
    """
    Build a k-d tree from a list of 2-D points.

    Parameters
    ----------
    points : list[Point2D]

    Returns
    -------
    KDTree
    """
    pts = np.array([[p.x, p.y] for p in points])
    k = 2

    def _build(arr: np.ndarray, depth: int) -> Optional[_KDNode]:
        if len(arr) == 0:
            return None
        axis = depth % k
        sorted_idx = np.argsort(arr[:, axis])
        arr = arr[sorted_idx]
        mid = len(arr) // 2
        return _KDNode(
            point=arr[mid],
            left=_build(arr[:mid], depth + 1),
            right=_build(arr[mid + 1:], depth + 1),
            axis=axis,
        )

    root = _build(pts, 0)
    return KDTree(root, k)
