using System.Drawing;
using System.Windows.Forms;

namespace _3S.CoDeSys.NWLEditor;

internal interface INWLDropCell
{
	Pos HiddenInsertion { get; set; }

	Pos GetDropPosition(object o, Point p);

	bool AcceptDropAt(object o, Pos pos);

	void PaintDropPositions(PaintEventArgs e, object dropObj, Point dropPoint);

	bool Contains(Pos position, Point p, out Rectangle r);
}
