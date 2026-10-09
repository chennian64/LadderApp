using System.Drawing;

namespace _3S.CoDeSys.NWLEditor;

internal interface INWLDragCell
{
	bool CanBeginDrag(Point p);
}
