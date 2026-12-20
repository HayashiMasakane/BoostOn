#pragma once
#include <array>
#include"System/CommonTypes.h"

namespace System
{
    namespace Math
    {
        class BezierCurve3
        {
        private:
            std::array<Vector3, 4> m_points;

        public:
            BezierCurve3() = default;
            BezierCurve3(const std::array<Vector3, 4>& _points);

            void SetPoints(const std::array<Vector3, 4>& _points);

            Vector3 Evaluate(float _t) const;



        };

    }
}

