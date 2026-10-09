using System;
using System.Drawing;

namespace Inovance.InoPro.InoControls;

public abstract class SmallImageBasedTreeTableViewRenderer : ITreeTableViewRenderer
{
	public virtual void DrawCell(TreeTableViewNode node, int nModelColumnIndex, Graphics g)
	{
		if (node == null)
		{
			throw new ArgumentNullException("node");
		}
		object value = node.CellValues[nModelColumnIndex];
		Rectangle bounds = node.GetBounds(nModelColumnIndex, CellBoundsPortion.CellLabel);
		if (IsValidValue(value))
		{
			Image imageByValue = GetImageByValue(value);
			g.DrawImageUnscaled(imageByValue, bounds.Left + (bounds.Width - imageByValue.Width) / 2, bounds.Top + (bounds.Height - imageByValue.Height) / 2, imageByValue.Width, imageByValue.Height);
		}
	}

	public virtual Rectangle GetEditableArea(TreeTableViewNode node, int nModelColumnIndex, Graphics g)
	{
		if (node == null)
		{
			throw new ArgumentNullException("node");
		}
		return node.GetBounds(nModelColumnIndex, CellBoundsPortion.CellLabel);
	}

	protected abstract Image GetImageByValue(object value);

	public abstract int GetPreferredWidth(TreeTableViewNode node, int nColumnIndex, Graphics g);

	public virtual string GetStringRepresentation(TreeTableViewNode node, int nColumnIndex)
	{
		return string.Empty;
	}

	protected abstract bool IsValidValue(object value);
}
