"""
HaLa Computational Geometry - Primitives

Provides Point2D, Point3D, Vector2D, Vector3D, Line2D, Segment2D, Ray2D,
Circle, Triangle, Polygon, Rectangle, AABB, Plane, Sphere, Box3D.
All from scratch using only numpy.
"""

from typing import List, Optional, Tuple
import numpy as np


# ===================================================================
# Point2D
# ===================================================================

class Point2D:
    """2-D point with arithmetic, distance, and rotation."""

    __slots__ = ('x', 'y')

    def __init__(self, x: float = 0.0, y: float = 0.0):
        self.x = float(x)
        self.y = float(y)

    # -- arithmetic --
    def __add__(self, other: 'Point2D') -> 'Point2D':
        return Point2D(self.x + other.x, self.y + other.y)

    def __sub__(self, other: 'Point2D') -> 'Point2D':
        return Point2D(self.x - other.x, self.y - other.y)

    def __mul__(self, s: float) -> 'Point2D':
        return Point2D(self.x * s, self.y * s)

    def __rmul__(self, s: float) -> 'Point2D':
        return self.__mul__(s)

    def __truediv__(self, s: float) -> 'Point2D':
        return Point2D(self.x / s, self.y / s)

    def __neg__(self) -> 'Point2D':
        return Point2D(-self.x, -self.y)

    def __eq__(self, other: object) -> bool:
        if not isinstance(other, Point2D):
            return NotImplemented
        return np.isclose(self.x, other.x) and np.isclose(self.y, other.y)

    def __repr__(self) -> str:
        return f"Point2D({self.x:.6g}, {self.y:.6g})"

    # -- geometry helpers --
    def dot(self, other: 'Point2D') -> float:
        return self.x * other.x + self.y * other.y

    def cross(self, other: 'Point2D') -> float:
        """2-D cross product (scalar)."""
        return self.x * other.y - self.y * other.x

    def norm(self) -> float:
        return float(np.sqrt(self.x ** 2 + self.y ** 2))

    def normalize(self) -> 'Point2D':
        n = self.norm()
        return self / n if n > 0 else Point2D(0, 0)

    def distance_to(self, other: 'Point2D') -> float:
        return float(np.sqrt((self.x - other.x) ** 2 + (self.y - other.y) ** 2))

    def angle(self) -> float:
        """Angle from positive x-axis in radians."""
        return float(np.arctan2(self.y, self.x))

    def rotate(self, angle: float) -> 'Point2D':
        """Rotate around the origin by *angle* radians."""
        c, s = np.cos(angle), np.sin(angle)
        return Point2D(c * self.x - s * self.y, s * self.x + c * self.y)

    def to_array(self) -> np.ndarray:
        return np.array([self.x, self.y])

    @classmethod
    def from_array(cls, a: np.ndarray) -> 'Point2D':
        return cls(float(a[0]), float(a[1]))


# ===================================================================
# Point3D
# ===================================================================

class Point3D:
    """3-D point with arithmetic, distance, cross product."""

    __slots__ = ('x', 'y', 'z')

    def __init__(self, x: float = 0.0, y: float = 0.0, z: float = 0.0):
        self.x = float(x)
        self.y = float(y)
        self.z = float(z)

    def __add__(self, other: 'Point3D') -> 'Point3D':
        return Point3D(self.x + other.x, self.y + other.y, self.z + other.z)

    def __sub__(self, other: 'Point3D') -> 'Point3D':
        return Point3D(self.x - other.x, self.y - other.y, self.z - other.z)

    def __mul__(self, s: float) -> 'Point3D':
        return Point3D(self.x * s, self.y * s, self.z * s)

    def __rmul__(self, s: float) -> 'Point3D':
        return self.__mul__(s)

    def __truediv__(self, s: float) -> 'Point3D':
        return Point3D(self.x / s, self.y / s, self.z / s)

    def __neg__(self) -> 'Point3D':
        return Point3D(-self.x, -self.y, -self.z)

    def __eq__(self, other: object) -> bool:
        if not isinstance(other, Point3D):
            return NotImplemented
        return (np.isclose(self.x, other.x) and np.isclose(self.y, other.y)
                and np.isclose(self.z, other.z))

    def __repr__(self) -> str:
        return f"Point3D({self.x:.6g}, {self.y:.6g}, {self.z:.6g})"

    def dot(self, other: 'Point3D') -> float:
        return self.x * other.x + self.y * other.y + self.z * other.z

    def cross(self, other: 'Point3D') -> 'Point3D':
        return Point3D(
            self.y * other.z - self.z * other.y,
            self.z * other.x - self.x * other.z,
            self.x * other.y - self.y * other.x,
        )

    def norm(self) -> float:
        return float(np.sqrt(self.x ** 2 + self.y ** 2 + self.z ** 2))

    def normalize(self) -> 'Point3D':
        n = self.norm()
        return self / n if n > 0 else Point3D(0, 0, 0)

    def distance_to(self, other: 'Point3D') -> float:
        return float(np.sqrt((self.x - other.x) ** 2 + (self.y - other.y) ** 2
                             + (self.z - other.z) ** 2))

    def angle_with(self, other: 'Point3D') -> float:
        """Angle between two vectors in radians."""
        d = self.dot(other)
        n1, n2 = self.norm(), other.norm()
        if n1 == 0 or n2 == 0:
            return 0.0
        return float(np.arccos(np.clip(d / (n1 * n2), -1, 1)))

    def to_array(self) -> np.ndarray:
        return np.array([self.x, self.y, self.z])

    @classmethod
    def from_array(cls, a: np.ndarray) -> 'Point3D':
        return cls(float(a[0]), float(a[1]), float(a[2]))


# ===================================================================
# Vector2D / Vector3D  (thin aliases with extra helpers)
# ===================================================================

class Vector2D(Point2D):
    """2-D vector (inherits Point2D arithmetic, adds angle_with)."""

    def __repr__(self) -> str:
        return f"Vector2D({self.x:.6g}, {self.y:.6g})"

    def angle_with(self, other: 'Vector2D') -> float:
        d = self.dot(other)
        n1, n2 = self.norm(), other.norm()
        if n1 == 0 or n2 == 0:
            return 0.0
        return float(np.arccos(np.clip(d / (n1 * n2), -1, 1)))


class Vector3D(Point3D):
    """3-D vector (inherits Point3D arithmetic)."""

    def __repr__(self) -> str:
        return f"Vector3D({self.x:.6g}, {self.y:.6g}, {self.z:.6g})"


# ===================================================================
# Line2D  (point + direction, infinite line)
# ===================================================================

class Line2D:
    """
    Infinite 2-D line defined by a point and a direction vector.
    """

    def __init__(self, point: Point2D, direction: Point2D):
        self.point = point
        self.direction = direction.normalize()

    def __repr__(self) -> str:
        return f"Line2D(point={self.point}, dir={self.direction})"

    def point_at(self, t: float) -> Point2D:
        return self.point + self.direction * t

    def distance_to_point(self, p: Point2D) -> float:
        v = p - self.point
        proj_len = v.dot(self.direction)
        proj = self.direction * proj_len
        perp = v - proj
        return perp.norm()

    def project(self, p: Point2D) -> Point2D:
        """Orthogonal projection of *p* onto the line."""
        v = p - self.point
        t = v.dot(self.direction)
        return self.point + self.direction * t


# ===================================================================
# Segment2D
# ===================================================================

class Segment2D:
    """2-D line segment between two endpoints."""

    def __init__(self, p1: Point2D, p2: Point2D):
        self.p1 = p1
        self.p2 = p2

    def __repr__(self) -> str:
        return f"Segment2D({self.p1}, {self.p2})"

    @property
    def length(self) -> float:
        return self.p1.distance_to(self.p2)

    @property
    def midpoint(self) -> Point2D:
        return (self.p1 + self.p2) / 2

    @property
    def direction(self) -> Point2D:
        return (self.p2 - self.p1).normalize()

    def point_at(self, t: float) -> Point2D:
        """Parametric point, t in [0, 1]."""
        return self.p1 + (self.p2 - self.p1) * t

    def distance_to_point(self, p: Point2D) -> float:
        v = self.p2 - self.p1
        w = p - self.p1
        c1 = w.dot(v)
        if c1 <= 0:
            return p.distance_to(self.p1)
        c2 = v.dot(v)
        if c2 <= c1:
            return p.distance_to(self.p2)
        t = c1 / c2
        proj = self.point_at(t)
        return p.distance_to(proj)

    def to_line(self) -> Line2D:
        return Line2D(self.p1, self.p2 - self.p1)


# ===================================================================
# Ray2D
# ===================================================================

class Ray2D:
    """2-D ray starting at *origin* in *direction*."""

    def __init__(self, origin: Point2D, direction: Point2D):
        self.origin = origin
        self.direction = direction.normalize()

    def __repr__(self) -> str:
        return f"Ray2D(origin={self.origin}, dir={self.direction})"

    def point_at(self, t: float) -> Point2D:
        return self.origin + self.direction * max(t, 0.0)


# ===================================================================
# Circle
# ===================================================================

class Circle:
    """Circle defined by center and radius."""

    def __init__(self, center: Point2D, radius: float):
        self.center = center
        self.radius = float(radius)

    def __repr__(self) -> str:
        return f"Circle(center={self.center}, r={self.radius:.6g})"

    def area(self) -> float:
        return np.pi * self.radius ** 2

    def circumference(self) -> float:
        return 2 * np.pi * self.radius

    def contains_point(self, p: Point2D) -> bool:
        return self.center.distance_to(p) <= self.radius + 1e-10

    def point_on_circle(self, angle: float) -> Point2D:
        return Point2D(self.center.x + self.radius * np.cos(angle),
                       self.center.y + self.radius * np.sin(angle))


# ===================================================================
# Triangle
# ===================================================================

class Triangle:
    """Triangle defined by three vertices."""

    def __init__(self, p1: Point2D, p2: Point2D, p3: Point2D):
        self.p1 = p1
        self.p2 = p2
        self.p3 = p3

    def __repr__(self) -> str:
        return f"Triangle({self.p1}, {self.p2}, {self.p3})"

    def area(self) -> float:
        v1 = self.p2 - self.p1
        v2 = self.p3 - self.p1
        return abs(v1.cross(v2)) / 2

    def perimeter(self) -> float:
        return (self.p1.distance_to(self.p2) +
                self.p2.distance_to(self.p3) +
                self.p3.distance_to(self.p1))

    def centroid(self) -> Point2D:
        return Point2D((self.p1.x + self.p2.x + self.p3.x) / 3,
                       (self.p1.y + self.p2.y + self.p3.y) / 3)

    def circumcenter(self) -> Point2D:
        """Center of the circumscribed circle."""
        ax, ay = self.p1.x, self.p1.y
        bx, by = self.p2.x, self.p2.y
        cx, cy = self.p3.x, self.p3.y
        d = 2 * (ax * (by - cy) + bx * (cy - ay) + cx * (ay - by))
        if abs(d) < 1e-12:
            return self.centroid()
        ux = ((ax ** 2 + ay ** 2) * (by - cy) +
              (bx ** 2 + by ** 2) * (cy - ay) +
              (cx ** 2 + cy ** 2) * (ay - by)) / d
        uy = ((ax ** 2 + ay ** 2) * (cx - bx) +
              (bx ** 2 + by ** 2) * (ax - cx) +
              (cx ** 2 + cy ** 2) * (bx - ax)) / d
        return Point2D(ux, uy)

    def circumcircle(self) -> Circle:
        """Circumscribed circle."""
        cc = self.circumcenter()
        r = cc.distance_to(self.p1)
        return Circle(cc, r)

    def incenter(self) -> Point2D:
        """Center of the inscribed circle."""
        a = self.p2.distance_to(self.p3)
        b = self.p1.distance_to(self.p3)
        c = self.p1.distance_to(self.p2)
        p = a + b + c
        return Point2D((a * self.p1.x + b * self.p2.x + c * self.p3.x) / p,
                       (a * self.p1.y + b * self.p2.y + c * self.p3.y) / p)

    def incircle(self) -> Circle:
        """Inscribed circle."""
        ic = self.incenter()
        r = 2 * self.area() / self.perimeter()
        return Circle(ic, r)

    def contains_point(self, p: Point2D) -> bool:
        def _sign(a: Point2D, b: Point2D, c: Point2D) -> float:
            return (a.x - c.x) * (b.y - c.y) - (b.x - c.x) * (a.y - c.y)
        d1 = _sign(p, self.p1, self.p2)
        d2 = _sign(p, self.p2, self.p3)
        d3 = _sign(p, self.p3, self.p1)
        has_neg = (d1 < 0) or (d2 < 0) or (d3 < 0)
        has_pos = (d1 > 0) or (d2 > 0) or (d3 > 0)
        return not (has_neg and has_pos)


# ===================================================================
# Polygon
# ===================================================================

class Polygon:
    """General 2-D polygon defined by an ordered list of vertices."""

    def __init__(self, vertices: List[Point2D]):
        self.vertices = list(vertices)

    def __repr__(self) -> str:
        return f"Polygon({len(self.vertices)} vertices)"

    @property
    def n_vertices(self) -> int:
        return len(self.vertices)

    def to_array(self) -> np.ndarray:
        return np.array([[v.x, v.y] for v in self.vertices])

    @classmethod
    def from_array(cls, a: np.ndarray) -> 'Polygon':
        return cls([Point2D(float(a[i, 0]), float(a[i, 1])) for i in range(len(a))])

    def area(self) -> float:
        """Signed area via the shoelace formula (absolute value returned)."""
        n = self.n_vertices
        if n < 3:
            return 0.0
        s = 0.0
        for i in range(n):
            j = (i + 1) % n
            s += self.vertices[i].x * self.vertices[j].y
            s -= self.vertices[j].x * self.vertices[i].y
        return abs(s) / 2

    def signed_area(self) -> float:
        n = self.n_vertices
        s = 0.0
        for i in range(n):
            j = (i + 1) % n
            s += self.vertices[i].x * self.vertices[j].y
            s -= self.vertices[j].x * self.vertices[i].y
        return s / 2

    def perimeter(self) -> float:
        n = self.n_vertices
        return sum(self.vertices[i].distance_to(self.vertices[(i + 1) % n])
                   for i in range(n))

    def centroid(self) -> Point2D:
        n = self.n_vertices
        if n == 0:
            return Point2D(0, 0)
        A = self.signed_area()
        if abs(A) < 1e-12:
            cx = sum(v.x for v in self.vertices) / n
            cy = sum(v.y for v in self.vertices) / n
            return Point2D(cx, cy)
        cx = cy = 0.0
        for i in range(n):
            j = (i + 1) % n
            f = (self.vertices[i].x * self.vertices[j].y -
                 self.vertices[j].x * self.vertices[i].y)
            cx += (self.vertices[i].x + self.vertices[j].x) * f
            cy += (self.vertices[i].y + self.vertices[j].y) * f
        cx /= (6 * A)
        cy /= (6 * A)
        return Point2D(cx, cy)

    def is_convex(self) -> bool:
        n = self.n_vertices
        if n < 3:
            return True
        sign = None
        for i in range(n):
            v1 = self.vertices[(i + 1) % n] - self.vertices[i]
            v2 = self.vertices[(i + 2) % n] - self.vertices[(i + 1) % n]
            c = v1.cross(v2)
            if abs(c) > 1e-10:
                if sign is None:
                    sign = c > 0
                elif (c > 0) != sign:
                    return False
        return True

    def contains_point(self, p: Point2D) -> bool:
        """Ray-casting algorithm."""
        n = self.n_vertices
        if n < 3:
            return False
        inside = False
        j = n - 1
        for i in range(n):
            vi, vj = self.vertices[i], self.vertices[j]
            if ((vi.y > p.y) != (vj.y > p.y) and
                    p.x < (vj.x - vi.x) * (p.y - vi.y) / (vj.y - vi.y) + vi.x):
                inside = not inside
            j = i
        return inside


# ===================================================================
# Rectangle  (center, width, height, optional rotation)
# ===================================================================

class Rectangle:
    """Axis-aligned (or rotated) rectangle."""

    def __init__(self, center: Point2D, width: float, height: float,
                 angle: float = 0.0):
        self.center = center
        self.width = float(width)
        self.height = float(height)
        self.angle = float(angle)

    def __repr__(self) -> str:
        return (f"Rectangle(center={self.center}, w={self.width:.6g}, "
                f"h={self.height:.6g}, angle={self.angle:.6g})")

    def area(self) -> float:
        return self.width * self.height

    def perimeter(self) -> float:
        return 2 * (self.width + self.height)

    def corners(self) -> List[Point2D]:
        """Return the four corner points."""
        hw, hh = self.width / 2, self.height / 2
        pts = [Point2D(-hw, -hh), Point2D(hw, -hh),
               Point2D(hw, hh), Point2D(-hw, hh)]
        c, s = np.cos(self.angle), np.sin(self.angle)
        result = []
        for p in pts:
            rx = c * p.x - s * p.y + self.center.x
            ry = s * p.x + c * p.y + self.center.y
            result.append(Point2D(rx, ry))
        return result

    def to_polygon(self) -> Polygon:
        return Polygon(self.corners())

    def contains_point(self, p: Point2D) -> bool:
        # Rotate point into rectangle-local frame
        dx = p.x - self.center.x
        dy = p.y - self.center.y
        c, s = np.cos(-self.angle), np.sin(-self.angle)
        lx = c * dx - s * dy
        ly = s * dx + c * dy
        return abs(lx) <= self.width / 2 + 1e-10 and abs(ly) <= self.height / 2 + 1e-10


# ===================================================================
# AABB  (axis-aligned bounding box)
# ===================================================================

class AABB:
    """2-D axis-aligned bounding box."""

    def __init__(self, min_point: Point2D, max_point: Point2D):
        self.min_point = min_point
        self.max_point = max_point

    def __repr__(self) -> str:
        return f"AABB(min={self.min_point}, max={self.max_point})"

    @property
    def width(self) -> float:
        return self.max_point.x - self.min_point.x

    @property
    def height(self) -> float:
        return self.max_point.y - self.min_point.y

    @property
    def center(self) -> Point2D:
        return (self.min_point + self.max_point) / 2

    def area(self) -> float:
        return self.width * self.height

    def contains_point(self, p: Point2D) -> bool:
        return (self.min_point.x <= p.x <= self.max_point.x and
                self.min_point.y <= p.y <= self.max_point.y)

    def intersects(self, other: 'AABB') -> bool:
        return not (self.max_point.x < other.min_point.x or
                    other.max_point.x < self.min_point.x or
                    self.max_point.y < other.min_point.y or
                    other.max_point.y < self.min_point.y)

    def merge(self, other: 'AABB') -> 'AABB':
        return AABB(
            Point2D(min(self.min_point.x, other.min_point.x),
                    min(self.min_point.y, other.min_point.y)),
            Point2D(max(self.max_point.x, other.max_point.x),
                    max(self.max_point.y, other.max_point.y)),
        )

    @classmethod
    def from_points(cls, points: List[Point2D]) -> 'AABB':
        xs = [p.x for p in points]
        ys = [p.y for p in points]
        return cls(Point2D(min(xs), min(ys)), Point2D(max(xs), max(ys)))


# ===================================================================
# Plane  (3-D)
# ===================================================================

class Plane:
    """3-D plane defined by a point and a normal vector."""

    def __init__(self, point: Point3D, normal: Point3D):
        self.point = point
        self.normal = normal.normalize()

    def __repr__(self) -> str:
        return f"Plane(point={self.point}, normal={self.normal})"

    def distance_to_point(self, p: Point3D) -> float:
        return abs((p - self.point).dot(self.normal))

    def signed_distance(self, p: Point3D) -> float:
        return (p - self.point).dot(self.normal)

    def project(self, p: Point3D) -> Point3D:
        d = self.signed_distance(p)
        return p - self.normal * d

    def contains_point(self, p: Point3D, tol: float = 1e-10) -> bool:
        return abs(self.signed_distance(p)) < tol

    def intersect_line(self, origin: Point3D, direction: Point3D) -> Optional[Point3D]:
        """Intersection of a line (origin + t*direction) with this plane."""
        denom = direction.dot(self.normal)
        if abs(denom) < 1e-12:
            return None
        t = (self.point - origin).dot(self.normal) / denom
        return origin + direction * t


# ===================================================================
# Sphere
# ===================================================================

class Sphere:
    """3-D sphere."""

    def __init__(self, center: Point3D, radius: float):
        self.center = center
        self.radius = float(radius)

    def __repr__(self) -> str:
        return f"Sphere(center={self.center}, r={self.radius:.6g})"

    def volume(self) -> float:
        return (4 / 3) * np.pi * self.radius ** 3

    def surface_area(self) -> float:
        return 4 * np.pi * self.radius ** 2

    def contains_point(self, p: Point3D) -> bool:
        return self.center.distance_to(p) <= self.radius + 1e-10


# ===================================================================
# Box3D  (axis-aligned 3-D bounding box)
# ===================================================================

class Box3D:
    """3-D axis-aligned bounding box."""

    def __init__(self, min_point: Point3D, max_point: Point3D):
        self.min_point = min_point
        self.max_point = max_point

    def __repr__(self) -> str:
        return f"Box3D(min={self.min_point}, max={self.max_point})"

    @property
    def center(self) -> Point3D:
        return (self.min_point + self.max_point) / 2

    def volume(self) -> float:
        d = self.max_point - self.min_point
        return abs(d.x * d.y * d.z)

    def surface_area(self) -> float:
        d = self.max_point - self.min_point
        return 2 * (abs(d.x * d.y) + abs(d.y * d.z) + abs(d.x * d.z))

    def contains_point(self, p: Point3D) -> bool:
        return (self.min_point.x <= p.x <= self.max_point.x and
                self.min_point.y <= p.y <= self.max_point.y and
                self.min_point.z <= p.z <= self.max_point.z)

    def intersects(self, other: 'Box3D') -> bool:
        return not (self.max_point.x < other.min_point.x or
                    other.max_point.x < self.min_point.x or
                    self.max_point.y < other.min_point.y or
                    other.max_point.y < self.min_point.y or
                    self.max_point.z < other.min_point.z or
                    other.max_point.z < self.min_point.z)

    @classmethod
    def from_points(cls, points: List[Point3D]) -> 'Box3D':
        xs = [p.x for p in points]
        ys = [p.y for p in points]
        zs = [p.z for p in points]
        return cls(Point3D(min(xs), min(ys), min(zs)),
                   Point3D(max(xs), max(ys), max(zs)))


# ===================================================================
# Line3D  (point + direction, infinite 3-D line)
# ===================================================================

class Line3D:
    """
    Infinite 3-D line defined by a point and a direction vector.

    Parameters
    ----------
    point : Point3D
        A point on the line.
    direction : Point3D
        Direction vector (will be normalized).
    """

    def __init__(self, point: Point3D, direction: Point3D):
        self.point = point
        self.direction = direction.normalize()

    def __repr__(self) -> str:
        return f"Line3D(point={self.point}, dir={self.direction})"

    def point_at(self, t: float) -> Point3D:
        """Return the point at parameter *t* along the line."""
        return self.point + self.direction * t

    def distance_to_point(self, p: Point3D) -> float:
        """Shortest distance from *p* to this line."""
        v = p - self.point
        proj_len = v.dot(self.direction)
        proj = self.direction * proj_len
        perp = v - proj
        return perp.norm()

    def project(self, p: Point3D) -> Point3D:
        """Orthogonal projection of *p* onto the line."""
        v = p - self.point
        t = v.dot(self.direction)
        return self.point + self.direction * t

    def closest_point_to_line(self, other: 'Line3D') -> Tuple[Point3D, Point3D, float]:
        """
        Find the closest points between this line and *other*.

        Returns (point_on_self, point_on_other, distance).
        """
        w0 = self.point - other.point
        a = self.direction.dot(self.direction)
        b = self.direction.dot(other.direction)
        c = other.direction.dot(other.direction)
        d = self.direction.dot(w0)
        e = other.direction.dot(w0)

        denom = a * c - b * b
        if abs(denom) < 1e-12:
            # Lines are parallel
            t_self = 0.0
            t_other = e / c if abs(c) > 1e-12 else 0.0
        else:
            t_self = (b * e - c * d) / denom
            t_other = (a * e - b * d) / denom

        p1 = self.point_at(t_self)
        p2 = other.point_at(t_other)
        return p1, p2, p1.distance_to(p2)

    def distance_to_line(self, other: 'Line3D') -> float:
        """Shortest distance between two 3-D lines."""
        _, _, dist = self.closest_point_to_line(other)
        return dist


# ===================================================================
# Segment3D
# ===================================================================

class Segment3D:
    """3-D line segment between two endpoints."""

    def __init__(self, p1: Point3D, p2: Point3D):
        self.p1 = p1
        self.p2 = p2

    def __repr__(self) -> str:
        return f"Segment3D({self.p1}, {self.p2})"

    @property
    def length(self) -> float:
        return self.p1.distance_to(self.p2)

    @property
    def midpoint(self) -> Point3D:
        return (self.p1 + self.p2) / 2

    @property
    def direction(self) -> Point3D:
        return (self.p2 - self.p1).normalize()

    def point_at(self, t: float) -> Point3D:
        """Parametric point, t in [0, 1]."""
        return self.p1 + (self.p2 - self.p1) * t

    def distance_to_point(self, p: Point3D) -> float:
        """Shortest distance from *p* to this segment."""
        v = self.p2 - self.p1
        w = p - self.p1
        c1 = w.dot(v)
        if c1 <= 0:
            return p.distance_to(self.p1)
        c2 = v.dot(v)
        if c2 <= c1:
            return p.distance_to(self.p2)
        t = c1 / c2
        proj = self.point_at(t)
        return p.distance_to(proj)

    def to_line(self) -> Line3D:
        return Line3D(self.p1, self.p2 - self.p1)


# ===================================================================
# Ray3D
# ===================================================================

class Ray3D:
    """3-D ray starting at *origin* in *direction*."""

    def __init__(self, origin: Point3D, direction: Point3D):
        self.origin = origin
        self.direction = direction.normalize()

    def __repr__(self) -> str:
        return f"Ray3D(origin={self.origin}, dir={self.direction})"

    def point_at(self, t: float) -> Point3D:
        """Return the point at parameter *t* (clamped to >= 0)."""
        return self.origin + self.direction * max(t, 0.0)

    def intersect_sphere(self, sphere: 'Sphere') -> List[Point3D]:
        """
        Compute intersection points of this ray with a sphere.

        Returns 0, 1, or 2 points.
        """
        oc = self.origin - sphere.center
        a = self.direction.dot(self.direction)
        b = 2.0 * oc.dot(self.direction)
        c = oc.dot(oc) - sphere.radius * sphere.radius
        discriminant = b * b - 4 * a * c

        if discriminant < -1e-10:
            return []

        if discriminant < 1e-10:
            t = -b / (2 * a)
            if t >= -1e-10:
                return [self.point_at(max(t, 0.0))]
            return []

        sqrt_disc = np.sqrt(max(discriminant, 0.0))
        t1 = (-b - sqrt_disc) / (2 * a)
        t2 = (-b + sqrt_disc) / (2 * a)

        results = []
        if t1 >= -1e-10:
            results.append(self.point_at(max(t1, 0.0)))
        if t2 >= -1e-10:
            results.append(self.point_at(max(t2, 0.0)))
        return results

    def intersect_plane(self, plane: 'Plane') -> Optional[Point3D]:
        """
        Compute intersection of this ray with a plane.

        Returns None if the ray is parallel to the plane or points away.
        """
        denom = self.direction.dot(plane.normal)
        if abs(denom) < 1e-12:
            return None
        t = (plane.point - self.origin).dot(plane.normal) / denom
        if t < -1e-10:
            return None
        return self.point_at(max(t, 0.0))

    def intersect_aabb(self, box: 'Box3D') -> Optional[Tuple[float, float]]:
        """
        Ray-AABB intersection using the slab method.

        Returns (t_near, t_far) or None if no intersection.
        """
        t_near = -float('inf')
        t_far = float('inf')

        for axis in range(3):
            origin_val = [self.origin.x, self.origin.y, self.origin.z][axis]
            dir_val = [self.direction.x, self.direction.y, self.direction.z][axis]
            min_val = [box.min_point.x, box.min_point.y, box.min_point.z][axis]
            max_val = [box.max_point.x, box.max_point.y, box.max_point.z][axis]

            if abs(dir_val) < 1e-12:
                if origin_val < min_val or origin_val > max_val:
                    return None
            else:
                t1 = (min_val - origin_val) / dir_val
                t2 = (max_val - origin_val) / dir_val
                if t1 > t2:
                    t1, t2 = t2, t1
                t_near = max(t_near, t1)
                t_far = min(t_far, t2)
                if t_near > t_far:
                    return None

        if t_far < 0:
            return None
        return (max(t_near, 0.0), t_far)


# ===================================================================
# OBB  (Oriented Bounding Box, 2-D)
# ===================================================================

class OBB:
    """
    2-D oriented bounding box defined by center, half-extents, and rotation.

    Parameters
    ----------
    center : Point2D
        Center of the box.
    half_width : float
        Half-extent along the local x-axis.
    half_height : float
        Half-extent along the local y-axis.
    angle : float
        Rotation angle in radians.
    """

    def __init__(self, center: Point2D, half_width: float, half_height: float,
                 angle: float = 0.0):
        self.center = center
        self.half_width = float(half_width)
        self.half_height = float(half_height)
        self.angle = float(angle)
        # Precompute local axes
        ca, sa = np.cos(angle), np.sin(angle)
        self._axis_x = Point2D(float(ca), float(sa))
        self._axis_y = Point2D(float(-sa), float(ca))

    def __repr__(self) -> str:
        return (f"OBB(center={self.center}, hw={self.half_width:.6g}, "
                f"hh={self.half_height:.6g}, angle={self.angle:.6g})")

    @property
    def width(self) -> float:
        return self.half_width * 2

    @property
    def height(self) -> float:
        return self.half_height * 2

    def area(self) -> float:
        return self.width * self.height

    def corners(self) -> List[Point2D]:
        """Return the four corner points in CCW order."""
        ax = self._axis_x * self.half_width
        ay = self._axis_y * self.half_height
        return [
            self.center - ax - ay,
            self.center + ax - ay,
            self.center + ax + ay,
            self.center - ax + ay,
        ]

    def to_polygon(self) -> 'Polygon':
        return Polygon(self.corners())

    def contains_point(self, p: Point2D) -> bool:
        """Test if *p* is inside this OBB."""
        d = p - self.center
        proj_x = abs(d.dot(self._axis_x))
        proj_y = abs(d.dot(self._axis_y))
        return proj_x <= self.half_width + 1e-10 and proj_y <= self.half_height + 1e-10

    def intersects_obb(self, other: 'OBB') -> bool:
        """
        Test intersection with another OBB using the Separating Axis Theorem.
        """
        axes = [self._axis_x, self._axis_y, other._axis_x, other._axis_y]
        corners_a = self.corners()
        corners_b = other.corners()

        for axis in axes:
            # Project all corners onto the axis
            projs_a = [c.dot(axis) for c in corners_a]
            projs_b = [c.dot(axis) for c in corners_b]
            min_a, max_a = min(projs_a), max(projs_a)
            min_b, max_b = min(projs_b), max(projs_b)
            if max_a < min_b - 1e-10 or max_b < min_a - 1e-10:
                return False
        return True

    def intersects_aabb(self, aabb: 'AABB') -> bool:
        """Test intersection with an AABB using SAT."""
        obb_other = OBB(
            aabb.center,
            aabb.width / 2,
            aabb.height / 2,
            0.0
        )
        return self.intersects_obb(obb_other)

    @classmethod
    def from_points(cls, points: List[Point2D]) -> 'OBB':
        """
        Compute the minimum-area OBB for a set of 2-D points
        using rotating calipers on the convex hull.
        """
        if len(points) < 2:
            if len(points) == 1:
                return cls(points[0], 0.0, 0.0, 0.0)
            return cls(Point2D(0, 0), 0.0, 0.0, 0.0)

        # Compute convex hull
        pts = sorted(points, key=lambda p: (p.x, p.y))
        n = len(pts)
        if n < 3:
            cx = (pts[0].x + pts[-1].x) / 2
            cy = (pts[0].y + pts[-1].y) / 2
            d = pts[0].distance_to(pts[-1])
            angle = np.arctan2(pts[-1].y - pts[0].y, pts[-1].x - pts[0].x)
            return cls(Point2D(cx, cy), d / 2, 0.0, float(angle))

        def _cross(o, a, b):
            return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x)

        lower = []
        for p in pts:
            while len(lower) >= 2 and _cross(lower[-2], lower[-1], p) <= 0:
                lower.pop()
            lower.append(p)
        upper = []
        for p in reversed(pts):
            while len(upper) >= 2 and _cross(upper[-2], upper[-1], p) <= 0:
                upper.pop()
            upper.append(p)
        hull = lower[:-1] + upper[:-1]
        nh = len(hull)

        min_area = float('inf')
        best_center = Point2D(0, 0)
        best_hw = 0.0
        best_hh = 0.0
        best_angle = 0.0

        for i in range(nh):
            edge = hull[(i + 1) % nh] - hull[i]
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
                ca2, sa2 = np.cos(angle), np.sin(angle)
                best_center = Point2D(
                    float(ca2 * cx_r - sa2 * cy_r),
                    float(sa2 * cx_r + ca2 * cy_r)
                )
                best_hw = w / 2
                best_hh = h / 2
                best_angle = float(angle)

        return cls(best_center, best_hw, best_hh, best_angle)


# ===================================================================
# Ellipse
# ===================================================================

class Ellipse:
    """
    2-D ellipse defined by center, semi-major axis, semi-minor axis, and rotation.

    Parameters
    ----------
    center : Point2D
    semi_major : float
        Semi-major axis length.
    semi_minor : float
        Semi-minor axis length.
    angle : float
        Rotation angle in radians (default 0).
    """

    def __init__(self, center: Point2D, semi_major: float, semi_minor: float,
                 angle: float = 0.0):
        self.center = center
        self.semi_major = float(semi_major)
        self.semi_minor = float(semi_minor)
        self.angle = float(angle)

    def __repr__(self) -> str:
        return (f"Ellipse(center={self.center}, a={self.semi_major:.6g}, "
                f"b={self.semi_minor:.6g}, angle={self.angle:.6g})")

    def area(self) -> float:
        return np.pi * self.semi_major * self.semi_minor

    def circumference_approx(self) -> float:
        """Approximate circumference using Ramanujan's formula."""
        a, b = self.semi_major, self.semi_minor
        h = ((a - b) / (a + b)) ** 2
        return float(np.pi * (a + b) * (1 + 3 * h / (10 + np.sqrt(4 - 3 * h))))

    def eccentricity(self) -> float:
        a, b = max(self.semi_major, self.semi_minor), min(self.semi_major, self.semi_minor)
        if a == 0:
            return 0.0
        return float(np.sqrt(1 - (b / a) ** 2))

    def point_on_ellipse(self, t: float) -> Point2D:
        """
        Point on the ellipse at parameter *t* (radians).
        """
        lx = self.semi_major * np.cos(t)
        ly = self.semi_minor * np.sin(t)
        ca, sa = np.cos(self.angle), np.sin(self.angle)
        return Point2D(
            float(self.center.x + ca * lx - sa * ly),
            float(self.center.y + sa * lx + ca * ly)
        )

    def contains_point(self, p: Point2D) -> bool:
        """Test if *p* is inside the ellipse."""
        dx = p.x - self.center.x
        dy = p.y - self.center.y
        ca, sa = np.cos(-self.angle), np.sin(-self.angle)
        lx = ca * dx - sa * dy
        ly = sa * dx + ca * dy
        if self.semi_major == 0 or self.semi_minor == 0:
            return False
        return (lx / self.semi_major) ** 2 + (ly / self.semi_minor) ** 2 <= 1.0 + 1e-10

    def foci(self) -> Tuple[Point2D, Point2D]:
        """Return the two foci of the ellipse."""
        a, b = self.semi_major, self.semi_minor
        c = np.sqrt(abs(a * a - b * b))
        ca, sa = np.cos(self.angle), np.sin(self.angle)
        f1 = Point2D(
            float(self.center.x + c * ca),
            float(self.center.y + c * sa)
        )
        f2 = Point2D(
            float(self.center.x - c * ca),
            float(self.center.y - c * sa)
        )
        return f1, f2

    def to_polygon(self, n_segments: int = 64) -> 'Polygon':
        """Approximate the ellipse as a polygon with *n_segments* sides."""
        pts = []
        for i in range(n_segments):
            t = 2 * np.pi * i / n_segments
            pts.append(self.point_on_ellipse(t))
        return Polygon(pts)


# ===================================================================
# Intersection tests between primitive pairs
# ===================================================================

def intersect_circle_line(circle: Circle, line: Line2D) -> List[Point2D]:
    """
    Compute intersection points of a circle and an infinite line.

    Returns 0, 1, or 2 points.
    """
    # Project circle center onto line
    proj = line.project(circle.center)
    d = circle.center.distance_to(proj)

    if d > circle.radius + 1e-10:
        return []

    if abs(d - circle.radius) < 1e-10:
        return [proj]

    # Distance along line from projection to intersection points
    h = np.sqrt(max(circle.radius ** 2 - d ** 2, 0.0))
    p1 = proj + line.direction * h
    p2 = proj - line.direction * h
    return [p1, p2]


def intersect_circle_segment(circle: Circle, segment: Segment2D) -> List[Point2D]:
    """
    Compute intersection points of a circle and a line segment.

    Returns 0, 1, or 2 points.
    """
    line = segment.to_line()
    candidates = intersect_circle_line(circle, line)

    results = []
    for p in candidates:
        # Check if point is on the segment
        v = segment.p2 - segment.p1
        w = p - segment.p1
        t = w.dot(v) / max(v.dot(v), 1e-12)
        if -1e-10 <= t <= 1.0 + 1e-10:
            results.append(p)
    return results


def intersect_aabb_aabb(a: AABB, b: AABB) -> bool:
    """Test if two AABBs intersect."""
    return a.intersects(b)


def intersect_sphere_sphere(s1: Sphere, s2: Sphere) -> bool:
    """Test if two spheres intersect."""
    d = s1.center.distance_to(s2.center)
    return d <= s1.radius + s2.radius + 1e-10


def intersect_sphere_plane(sphere: Sphere, plane: Plane) -> Optional[Tuple[Point3D, float]]:
    """
    Compute intersection circle of a sphere and a plane.

    Returns (center, radius) of the intersection circle, or None.
    """
    d = plane.signed_distance(sphere.center)
    if abs(d) > sphere.radius + 1e-10:
        return None
    r_sq = sphere.radius ** 2 - d ** 2
    if r_sq < 0:
        r_sq = 0.0
    center = sphere.center - plane.normal * d
    return center, float(np.sqrt(r_sq))


def intersect_plane_plane(p1: Plane, p2: Plane) -> Optional[Tuple[Point3D, Point3D]]:
    """
    Compute intersection line of two planes.

    Returns (point_on_line, direction) or None if planes are parallel.
    """
    d = p1.normal.cross(p2.normal)
    if d.norm() < 1e-10:
        return None

    direction = d.normalize()

    # Find a point on the intersection line
    # Solve the system: n1 . p = n1 . p1.point, n2 . p = n2 . p2.point
    d1 = p1.normal.dot(p1.point)
    d2 = p2.normal.dot(p2.point)

    n1 = p1.normal
    n2 = p2.normal

    # Use the component with largest absolute value in direction
    abs_d = [abs(direction.x), abs(direction.y), abs(direction.z)]
    max_axis = abs_d.index(max(abs_d))

    if max_axis == 0:
        # Set x = 0, solve for y, z
        det = n1.y * n2.z - n1.z * n2.y
        if abs(det) < 1e-12:
            return None
        y = (d1 * n2.z - d2 * n1.z) / det
        z = (n1.y * d2 - n2.y * d1) / det
        point = Point3D(0, y, z)
    elif max_axis == 1:
        # Set y = 0, solve for x, z
        det = n1.x * n2.z - n1.z * n2.x
        if abs(det) < 1e-12:
            return None
        x = (d1 * n2.z - d2 * n1.z) / det
        z = (n1.x * d2 - n2.x * d1) / det
        point = Point3D(x, 0, z)
    else:
        # Set z = 0, solve for x, y
        det = n1.x * n2.y - n1.y * n2.x
        if abs(det) < 1e-12:
            return None
        x = (d1 * n2.y - d2 * n1.y) / det
        y = (n1.x * d2 - n2.x * d1) / det
        point = Point3D(x, y, 0)

    return point, direction


def intersect_ray_triangle(ray: Ray3D, p0: Point3D, p1: Point3D,
                           p2: Point3D) -> Optional[Tuple[float, float, float]]:
    """
    Moller-Trumbore ray-triangle intersection.

    Parameters
    ----------
    ray : Ray3D
    p0, p1, p2 : Point3D
        Triangle vertices.

    Returns
    -------
    (t, u, v) where t is the ray parameter and (u, v) are barycentric
    coordinates, or None if no intersection.
    """
    edge1 = p1 - p0
    edge2 = p2 - p0
    h = ray.direction.cross(edge2)
    a = edge1.dot(h)

    if abs(a) < 1e-12:
        return None

    f = 1.0 / a
    s = ray.origin - p0
    u = f * s.dot(h)

    if u < 0.0 or u > 1.0:
        return None

    q = s.cross(edge1)
    v = f * ray.direction.dot(q)

    if v < 0.0 or u + v > 1.0:
        return None

    t = f * edge2.dot(q)

    if t > 1e-10:
        return (t, u, v)
    return None


def intersect_line_plane(line: Line3D, plane: Plane) -> Optional[Point3D]:
    """
    Compute intersection of a 3-D line with a plane.

    Returns None if the line is parallel to the plane.
    """
    return plane.intersect_line(line.point, line.direction)


def intersect_segment_plane(segment: Segment3D, plane: Plane) -> Optional[Point3D]:
    """
    Compute intersection of a 3-D segment with a plane.

    Returns None if no intersection within the segment bounds.
    """
    d = segment.p2 - segment.p1
    denom = d.dot(plane.normal)
    if abs(denom) < 1e-12:
        return None
    t = (plane.point - segment.p1).dot(plane.normal) / denom
    if t < -1e-10 or t > 1.0 + 1e-10:
        return None
    return segment.point_at(max(0.0, min(1.0, t)))


def point_in_sphere(point: Point3D, sphere: Sphere) -> bool:
    """Test if a point is inside a sphere."""
    return sphere.contains_point(point)


def point_in_aabb(point: Point2D, aabb: AABB) -> bool:
    """Test if a 2-D point is inside an AABB."""
    return aabb.contains_point(point)


def point_in_box3d(point: Point3D, box: Box3D) -> bool:
    """Test if a 3-D point is inside a Box3D."""
    return box.contains_point(point)


def point_on_plane(point: Point3D, plane: Plane, tol: float = 1e-10) -> bool:
    """Test if a point lies on a plane."""
    return plane.contains_point(point, tol)


def distance_point_plane(point: Point3D, plane: Plane) -> float:
    """Signed distance from a point to a plane."""
    return plane.signed_distance(point)


def distance_point_line3d(point: Point3D, line: Line3D) -> float:
    """Distance from a point to a 3-D line."""
    return line.distance_to_point(point)


def distance_point_segment3d(point: Point3D, segment: Segment3D) -> float:
    """Distance from a point to a 3-D segment."""
    return segment.distance_to_point(point)


def distance_line_line(line1: Line3D, line2: Line3D) -> float:
    """Distance between two 3-D lines."""
    return line1.distance_to_line(line2)
