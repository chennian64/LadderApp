using System.Drawing;
using System.Windows.Forms;

namespace _3S.CoDeSys.SFCEditor;

public interface ISFCDropCell
{
	Pos GetDropPosition(object o, Point p);

	bool AcceptDropAt(object o, Pos pos);

	void PaintDropPositions(PaintEventArgs e, object dropObj, Point dropPoint);

	bool Contains(Pos position, Point p, out Rectangle r);
}
