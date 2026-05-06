#define PY_SSIZE_T_CLEAN
#include <Python.h>
#include "../gis.h"

static PyObject* py_gis_init(PyObject* self, PyObject* args) {
    int result = hala_gis_init();
    return PyLong_FromLong(result);
}

static PyObject* py_gis_version(PyObject* self, PyObject* args) {
    const char* version = hala_gis_version();
    return PyUnicode_FromString(version);
}

static PyObject* py_ellipsoid_wgs84(PyObject* self, PyObject* args) {
    hala_ellipsoid_t ellipsoid = hala_ellipsoid_wgs84();
    return Py_BuildValue("(ddi)", ellipsoid.a, ellipsoid.f, ellipsoid.type);
}

static PyObject* py_geodetic_to_cartesian(PyObject* self, PyObject* args) {
    double lon, lat, height;
    if (!PyArg_ParseTuple(args, "ddd", &lon, &lat, &height)) {
        return NULL;
    }

    hala_geodetic_t geodetic = {lon, lat, height};
    hala_ellipsoid_t ellipsoid = hala_ellipsoid_wgs84();
    hala_cartesian_t cartesian;

    int result = hala_geodetic_to_cartesian(&geodetic, &ellipsoid, &cartesian);
    if (result != 0) {
        PyErr_SetString(PyExc_RuntimeError, "Conversion failed");
        return NULL;
    }

    return Py_BuildValue("(ddd)", cartesian.x, cartesian.y, cartesian.z);
}

static PyObject* py_cartesian_to_geodetic(PyObject* self, PyObject* args) {
    double x, y, z;
    if (!PyArg_ParseTuple(args, "ddd", &x, &y, &z)) {
        return NULL;
    }

    hala_cartesian_t cartesian = {x, y, z};
    hala_ellipsoid_t ellipsoid = hala_ellipsoid_wgs84();
    hala_geodetic_t geodetic;

    int result = hala_cartesian_to_geodetic(&cartesian, &ellipsoid, &geodetic);
    if (result != 0) {
        PyErr_SetString(PyExc_RuntimeError, "Conversion failed");
        return NULL;
    }

    return Py_BuildValue("(ddd)", geodetic.lon, geodetic.lat, geodetic.height);
}

static PyObject* py_geometry_create_point(PyObject* self, PyObject* args) {
    double x, y;
    if (!PyArg_ParseTuple(args, "dd", &x, &y)) {
        return NULL;
    }

    hala_geometry_t* geom = hala_geometry_create_point(x, y);
    if (!geom) {
        PyErr_SetString(PyExc_MemoryError, "Failed to create point");
        return NULL;
    }

    return PyLong_FromVoidPtr(geom);
}

static PyObject* py_geometry_destroy(PyObject* self, PyObject* args) {
    void* ptr;
    if (!PyArg_ParseTuple(args, "K", &ptr)) {
        return NULL;
    }

    hala_geometry_t* geom = (hala_geometry_t*)ptr;
    hala_geometry_destroy(geom);

    Py_RETURN_NONE;
}

static PyObject* py_geometry_get_bbox(PyObject* self, PyObject* args) {
    void* ptr;
    if (!PyArg_ParseTuple(args, "K", &ptr)) {
        return NULL;
    }

    hala_geometry_t* geom = (hala_geometry_t*)ptr;
    hala_bbox_t bbox = hala_geometry_get_bbox(geom);

    return Py_BuildValue("(dddd)", bbox.min_x, bbox.min_y, bbox.max_x, bbox.max_y);
}

static PyObject* py_spatial_index_create(PyObject* self, PyObject* args) {
    int type;
    if (!PyArg_ParseTuple(args, "i", &type)) {
        return NULL;
    }

    hala_spatial_index_t* index = hala_spatial_index_create((hala_index_type_t)type);
    if (!index) {
        PyErr_SetString(PyExc_MemoryError, "Failed to create spatial index");
        return NULL;
    }

    return PyLong_FromVoidPtr(index);
}

static PyObject* py_spatial_index_destroy(PyObject* self, PyObject* args) {
    void* ptr;
    if (!PyArg_ParseTuple(args, "K", &ptr)) {
        return NULL;
    }

    hala_spatial_index_t* index = (hala_spatial_index_t*)ptr;
    hala_spatial_index_destroy(index);

    Py_RETURN_NONE;
}

static PyMethodDef GISMethods[] = {
    {"init", py_gis_init, METH_NOARGS, "Initialize GIS module"},
    {"version", py_gis_version, METH_NOARGS, "Get GIS module version"},
    {"ellipsoid_wgs84", py_ellipsoid_wgs84, METH_NOARGS, "Get WGS84 ellipsoid"},
    {"geodetic_to_cartesian", py_geodetic_to_cartesian, METH_VARARGS, "Convert geodetic to cartesian"},
    {"cartesian_to_geodetic", py_cartesian_to_geodetic, METH_VARARGS, "Convert cartesian to geodetic"},
    {"geometry_create_point", py_geometry_create_point, METH_VARARGS, "Create point geometry"},
    {"geometry_destroy", py_geometry_destroy, METH_VARARGS, "Destroy geometry"},
    {"geometry_get_bbox", py_geometry_get_bbox, METH_VARARGS, "Get geometry bounding box"},
    {"spatial_index_create", py_spatial_index_create, METH_VARARGS, "Create spatial index"},
    {"spatial_index_destroy", py_spatial_index_destroy, METH_VARARGS, "Destroy spatial index"},
    {NULL, NULL, 0, NULL}
};

static struct PyModuleDef gismodule = {
    PyModuleDef_HEAD_INIT,
    "hala_gis",
    "HaLa GIS module",
    -1,
    GISMethods
};

PyMODINIT_FUNC PyInit_hala_gis(void) {
    return PyModule_Create(&gismodule);
}
