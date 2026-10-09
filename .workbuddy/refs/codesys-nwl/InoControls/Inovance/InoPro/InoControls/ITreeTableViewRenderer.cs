using System.Drawing;

namespace Inovance.InoPro.InoControls;

public interface ITreeTableViewRenderer
{
	void DrawCell(TreeTableViewNode node, int nColumnIndex, Graphics g);

	Rectangle GetEditableArea(TreeTableViewNode node, int nColumnIndex, Graphics g);

	int GetPreferredWidth(TreeTableViewNode node, int nColumnIndex, Graphics g);

	string GetStringRepresentation(TreeTableViewNode node, int nColumnIndex);
}
