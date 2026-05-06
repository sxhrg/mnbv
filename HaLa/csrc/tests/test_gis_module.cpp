/**
 * test_gis_module.cpp - GIS模块测试
 * 测试地理信息系统功能
 */
#include "hala_test_framework.hpp"
#include "hala_numerical_test.hpp"
#include <cmath>
#include <vector>

const double EARTH_RADIUS = 6371.0;  // km

// 经纬度转弧度
double deg_to_rad(double deg) {
    return deg * M_PI / 180.0;
}

// Haversine距离公式
double haversine_distance(double lat1, double lon1, double lat2, double lon2) {
    double dlat = deg_to_rad(lat2 - lat1);
    double dlon = deg_to_rad(lon2 - lon1);

    double a = std::sin(dlat/2) * std::sin(dlat/2) +
               std::cos(deg_to_rad(lat1)) * std::cos(deg_to_rad(lat2)) *
               std::sin(dlon/2) * std::sin(dlon/2);

    double c = 2 * std::atan2(std::sqrt(a), std::sqrt(1-a));
    return EARTH_RADIUS * c;
}

TEST(GIS, HaversineDistance) {
    // 北京到上海的距离
    double beijing_lat = 39.9042, beijing_lon = 116.4074;
    double shanghai_lat = 31.2304, shanghai_lon = 121.4737;

    double dist = haversine_distance(beijing_lat, beijing_lon,
                                     shanghai_lat, shanghai_lon);

    ASSERT_NEAR(dist, 1067.0, 50.0);  // 约1067公里
}

TEST(GIS, CoordinateConversion) {
    // WGS84 to Web Mercator (简化)
    double lat = 39.9042;
    double lon = 116.4074;

    double x = lon * 20037508.34 / 180.0;
    double y = std::log(std::tan((90.0 + lat) * M_PI / 360.0)) /
               (M_PI / 180.0) * 20037508.34 / 180.0;

    ASSERT_TRUE(std::abs(x) < 20037508.34);
    ASSERT_TRUE(std::abs(y) < 20037508.34);
}

TEST(GIS, BoundingBox) {
    // 计算点集的边界框
    std::vector<std::pair<double, double>> points = {
        {39.9, 116.4}, {40.0, 116.5}, {39.8, 116.3}
    };

    double min_lat = points[0].first, max_lat = points[0].first;
    double min_lon = points[0].second, max_lon = points[0].second;

    for (auto& p : points) {
        min_lat = std::min(min_lat, p.first);
        max_lat = std::max(max_lat, p.first);
        min_lon = std::min(min_lon, p.second);
        max_lon = std::max(max_lon, p.second);
    }

    ASSERT_DOUBLE_EQ(min_lat, 39.8);
    ASSERT_DOUBLE_EQ(max_lat, 40.0);
}

TEST(GIS, PointInPolygon) {
    // 射线法判断点是否在多边形内
    std::vector<std::pair<double, double>> polygon = {
        {0, 0}, {4, 0}, {4, 4}, {0, 4}
    };

    double px = 2.0, py = 2.0;

    bool inside = false;
    size_t j = polygon.size() - 1;
    for (size_t i = 0; i < polygon.size(); i++) {
        if ((polygon[i].second > py) != (polygon[j].second > py) &&
            px < (polygon[j].first - polygon[i].first) *
                 (py - polygon[i].second) /
                 (polygon[j].second - polygon[i].second) + polygon[i].first) {
            inside = !inside;
        }
        j = i;
    }

    ASSERT_TRUE(inside);
}

TEST(GIS, Bearing) {
    // 计算方位角
    double lat1 = 39.9, lon1 = 116.4;
    double lat2 = 40.0, lon2 = 116.5;

    double y = std::sin(deg_to_rad(lon2 - lon1)) * std::cos(deg_to_rad(lat2));
    double x = std::cos(deg_to_rad(lat1)) * std::sin(deg_to_rad(lat2)) -
               std::sin(deg_to_rad(lat1)) * std::cos(deg_to_rad(lat2)) *
               std::cos(deg_to_rad(lon2 - lon1));

    double bearing = std::atan2(y, x) * 180.0 / M_PI;
    bearing = std::fmod(bearing + 360.0, 360.0);

    ASSERT_GE(bearing, 0.0);
    ASSERT_LT(bearing, 360.0);
}

TEST(GIS, AreaCalculation) {
    // 简单多边形面积（平面近似）
    std::vector<std::pair<double, double>> polygon = {
        {0, 0}, {4, 0}, {4, 3}, {0, 3}
    };

    double area = 0.0;
    size_t j = polygon.size() - 1;
    for (size_t i = 0; i < polygon.size(); i++) {
        area += (polygon[j].first + polygon[i].first) *
                (polygon[j].second - polygon[i].second);
        j = i;
    }
    area = std::abs(area) / 2.0;

    ASSERT_DOUBLE_EQ(area, 12.0);
}

TEST(GIS, BufferZone) {
    // 点周围的缓冲区
    double center_lat = 39.9, center_lon = 116.4;
    double buffer_km = 10.0;

    // 简化：计算缓冲区半径（度）
    double buffer_deg = buffer_km / 111.0;  // 1度约111km

    ASSERT_NEAR(buffer_deg, 0.09, 0.01);
}

TEST(GIS, LineIntersection) {
    // 两条线段是否相交
    auto ccw = [](double ax, double ay, double bx, double by,
                  double cx, double cy) {
        return (cy - ay) * (bx - ax) > (by - ay) * (cx - ax);
    };

    // 线段1: (0,0) to (2,2)
    // 线段2: (0,2) to (2,0)
    bool intersect = ccw(0, 0, 0, 2, 2, 0) != ccw(2, 2, 0, 2, 2, 0) &&
                     ccw(0, 0, 2, 2, 0, 2) != ccw(0, 0, 2, 2, 2, 0);

    ASSERT_TRUE(intersect);
}

TEST(GIS, Centroid) {
    // 多边形质心
    std::vector<std::pair<double, double>> polygon = {
        {0, 0}, {4, 0}, {4, 4}, {0, 4}
    };

    double cx = 0.0, cy = 0.0;
    for (auto& p : polygon) {
        cx += p.first;
        cy += p.second;
    }
    cx /= polygon.size();
    cy /= polygon.size();

    ASSERT_DOUBLE_EQ(cx, 2.0);
    ASSERT_DOUBLE_EQ(cy, 2.0);
}

TEST(GIS, SpatialIndex) {
    // 简单的空间索引（网格）
    struct GridIndex {
        int get_cell(double x, double y, double cell_size) {
            int ix = static_cast<int>(x / cell_size);
            int iy = static_cast<int>(y / cell_size);
            return iy * 1000 + ix;  // 简化的哈希
        }
    };

    GridIndex index;
    int cell1 = index.get_cell(10.5, 20.3, 10.0);
    int cell2 = index.get_cell(15.2, 25.8, 10.0);

    ASSERT_EQ(cell1, cell2);  // 在同一网格
}

int main() {
    return RUN_ALL_TESTS();
}
