#ifndef LG_PATHTRACE_LIGHTS_GLSL
#define LG_PATHTRACE_LIGHTS_GLSL

float lgMisPowerHeuristic(float firstPdf, float secondPdf)
{
    const float first = max(firstPdf, 0.0);
    const float second = max(secondPdf, 0.0);
    const float firstSquare = first * first;
    const float secondSquare = second * second;
    const float denominator = firstSquare + secondSquare;
    return denominator > 0.0 ? firstSquare / denominator : 0.0;
}

#endif
