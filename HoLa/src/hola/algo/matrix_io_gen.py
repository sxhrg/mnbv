# Generator for matrix_io.h
import os
out = os.path.join(os.path.dirname(__file__), "matrix_io.h")
parts = []
def P(s): parts.append(s)
