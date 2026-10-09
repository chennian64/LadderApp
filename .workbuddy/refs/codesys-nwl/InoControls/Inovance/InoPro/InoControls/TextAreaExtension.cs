using System.Drawing;

namespace Inovance.InoPro.InoControls;

public abstract class TextAreaExtension
{
	public virtual void PaintValidLine(Graphics g, int nScreenLine, int nPhysicalLine, int nStart, int nEnd, int y)
	{
	}

	public virtual void PaintInvalidLine(Graphics g, int nScreenLine, int y)
	{
	}

	public virtual string GetToolTipText(int x, int y)
	{
		return null;
	}

	public virtual void PropertiesChanged()
	{
	}
}
