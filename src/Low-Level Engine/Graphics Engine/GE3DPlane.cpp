// C:\EEX\Low-Level Engine\Graphics Engine\GE3DPlane.cpp
// Unit flags (calibrated, docs/CALIBRATION.md "lle"): -O1 -G6 -MD -GR -DLOWLEVELENGINE_EXPORTS
#include <windows.h>

#include "lle/LowLevelEngineCore.h"
#include "lle/UWideString.h"
#include "lle/UString.h"
#include "lle/FSMemoryFile.h"
#include "lle/UMFastMath.h"
#include "lle/GE2DPoint.h"
#include "lle/GEVector.h"
#include "lle/GE3DPoint.h"
#include "lle/GE3DLine.h"
#include "lle/GE3DPlane.h"

// FUNCTION: LLE 0x1000d24d
// Defines the plane through three points (first point plus the unit normal of their cross product)
void GE3DPlane::Define(const GE3DPoint& inPoint1, const GE3DPoint& inPoint2, const GE3DPoint& inPoint3)
{
    GEVector theFirst(inPoint1.GetX() - inPoint2.GetX(), inPoint1.GetY() - inPoint2.GetY(),
                      inPoint1.GetZ() - inPoint2.GetZ());
    GEVector theSecond(inPoint2.GetX() - inPoint3.GetX(), inPoint2.GetY() - inPoint3.GetY(),
                       inPoint2.GetZ() - inPoint3.GetZ());
    this->mPoint = inPoint1;
    theSecond.CrossProduct(theFirst, this->mNormal);
    this->mNormal.Normalize();
}

// FUNCTION: LLE 0x1000d2c7
// Finds the line where this plane meets another; false when the planes are parallel
bool GE3DPlane::Intersects(const GE3DPlane& inPlane, GE3DLine& outLine) const
{
    GE3DPoint thePoint(this->mPoint);
    GE3DLine theLine;
    GEVector theNormal(this->mNormal);
    GEVector theDirection;
    GEVector thePerpendicular;
    float theT;
    theNormal.CrossProduct(inPlane.mNormal, theDirection);
    // the original's word 0x1009781c is 9.9999994e-11f (0x2edbe6fe), the folded square of 0.00001f; 1.0e-10f would
    // be 0x2edbe6ff
    if (theDirection.GetMagnitudeSquared() > 0.00001f * 0.00001f) {
        theNormal.CrossProduct(theDirection, thePerpendicular);
        theLine.SetStart(thePoint);
        theLine.SetDirection(thePerpendicular);
        theLine.Intersects(inPlane, theT);
        theLine.GetPointAt(theT, thePoint);
        outLine.SetStart(thePoint);
        outLine.SetDirection(theDirection);
        return true;
    } else
        return false;
}

// FUNCTION: LLE 0x1000d3a7
// Tells whether a point lies strictly on the normal's side of the plane
// port: in the four tests below theDeltaX, theDeltaY, theDeltaZ stand for theDelta, which never reaches memory in the
// original: its three differences stay on the x87 stack, unrounded, through the dot product
bool GE3DPlane::IsPointAbovePlane(const GE3DPoint& inPoint) const
{
    double theDeltaX = inPoint.GetX() - this->mPoint.GetX();
    double theDeltaY = inPoint.GetY() - this->mPoint.GetY();
    double theDeltaZ = inPoint.GetZ() - this->mPoint.GetZ();
    return this->mNormal.GetZ() * theDeltaZ + this->mNormal.GetY() * theDeltaY +
           this->mNormal.GetX() * theDeltaX > 0.0f;
}

// FUNCTION: LLE 0x1000d3ee
// Tells whether a point lies strictly behind the plane
bool GE3DPlane::IsPointBelowPlane(const GE3DPoint& inPoint) const
{
    double theDeltaX = inPoint.GetX() - this->mPoint.GetX();
    double theDeltaY = inPoint.GetY() - this->mPoint.GetY();
    double theDeltaZ = inPoint.GetZ() - this->mPoint.GetZ();
    return this->mNormal.GetZ() * theDeltaZ + this->mNormal.GetY() * theDeltaY +
           this->mNormal.GetX() * theDeltaX < 0.0f;
}

// FUNCTION: LLE 0x1000d435
// Tells whether a point lies on the plane or on the normal's side
bool GE3DPlane::IsPointOnOrAbovePlane(const GE3DPoint& inPoint) const
{
    double theDeltaX = inPoint.GetX() - this->mPoint.GetX();
    double theDeltaY = inPoint.GetY() - this->mPoint.GetY();
    double theDeltaZ = inPoint.GetZ() - this->mPoint.GetZ();
    return this->mNormal.GetZ() * theDeltaZ + this->mNormal.GetY() * theDeltaY +
           this->mNormal.GetX() * theDeltaX >= 0.0f;
}

// FUNCTION: LLE 0x1000d47c
// Tells whether a point lies on the plane or behind it
bool GE3DPlane::IsPointOnOrBelowPlane(const GE3DPoint& inPoint) const
{
    double theDeltaX = inPoint.GetX() - this->mPoint.GetX();
    double theDeltaY = inPoint.GetY() - this->mPoint.GetY();
    double theDeltaZ = inPoint.GetZ() - this->mPoint.GetZ();
    return this->mNormal.GetZ() * theDeltaZ + this->mNormal.GetY() * theDeltaY +
           this->mNormal.GetX() * theDeltaX <= 0.0f;
}

// FUNCTION: LLE 0x1000d4c3
// Tells whether a point lies on the plane (direction from the plane point within 1e-6 of perpendicular to the normal)
// port: theDot is a double: the original keeps it on the x87 stack, unrounded
bool GE3DPlane::IsPointOnPlane(const GE3DPoint& inPoint) const
{
    GEVector theDelta(inPoint.GetX() - this->mPoint.GetX(), inPoint.GetY() - this->mPoint.GetY(), inPoint.GetZ() - this->mPoint.GetZ());
    theDelta.Normalize();
    double theDot = theDelta.DotProduct(this->mNormal);
    return theDot > -0.000001f && theDot < 0.000001f;
}

// FUNCTION: LLE 0x1000d52f
// Loads the plane's point and normal from a file; returns the first read error
long GE3DPlane::Load(FSFile& inFile)
{
    long theResult = this->mPoint.Load(inFile);
    if (theResult == 0)
        theResult = this->mNormal.Load(inFile);
    return theResult;
}

// FUNCTION: LLE 0x1000d54f
// Saves the plane's point and normal to a file; returns the first write error
long GE3DPlane::Save(FSFile& inFile)
{
    long theResult = this->mPoint.Save(inFile);
    if (theResult == 0)
        theResult = this->mNormal.Save(inFile);
    return theResult;
}

// Compiler-generated for this unit (names in analysis/lle/names.txt):

// ---- Exported members with no address of their own (ICF-folded into GE3DLine's identical bodies 0xc61f/0xc66a)
GE3DPlane::GE3DPlane(const GE3DPoint& inPoint, const GEVector& inNormal)
{
    this->mPoint = inPoint;
    this->mNormal = inNormal;
}

GE3DPlane& GE3DPlane::operator=(const GE3DPlane& inPlane)
{
    this->mPoint = inPlane.mPoint;
    this->mNormal = inPlane.mNormal;
    return *this;
}
