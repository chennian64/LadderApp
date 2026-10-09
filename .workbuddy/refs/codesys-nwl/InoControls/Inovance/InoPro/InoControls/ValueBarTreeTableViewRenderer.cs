using System;
using System.Drawing;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls;

public class ValueBarTreeTableViewRenderer : ITreeTableViewRenderer
{
	private static int _preferredWidth = 150;

	private static int _startIntensity = 200;

	private static Brush blackBrush = new SolidBrush(Color.Black);

	private static ITreeTableViewRenderer s_bar = new ValueBarTreeTableViewRenderer();

	private static LabelTreeTableViewRenderer s_label = new LabelTreeTableViewRenderer(bPathEllipses: false);

	public static ITreeTableViewRenderer ValueBar => s_bar;

	public virtual void DrawCell(TreeTableViewNode node, int nModelColumnIndex, Graphics g)
	{
		if (node == null)
		{
			throw new ArgumentNullException("node");
		}
		object obj = node.CellValues[nModelColumnIndex];
		if (obj is string)
		{
			s_label.DrawCell(node, nModelColumnIndex, g);
			return;
		}
		LList<object> lList = obj as LList<object>;
		if (lList.Count <= 0)
		{
			return;
		}
		Rectangle bounds = node.GetBounds(nModelColumnIndex, CellBoundsPortion.CellLabel);
		int num = 0;
		int num2 = _startIntensity;
		int num3 = (255 - _startIntensity) / lList.Count;
		for (int i = 0; i < lList.Count; i++)
		{
			double num4 = 0.0;
			if (lList[i] is float)
			{
				num4 = (float)lList[i];
			}
			else if (lList[i] is double)
			{
				num4 = (double)lList[i];
			}
			if (num4 >= 0.0 && num4 <= 1.0)
			{
				num = (int)(num4 * (double)bounds.Width) - 8;
				if (num < 1)
				{
					num = 1;
				}
				using (Brush brush = new SolidBrush(Color.FromArgb(num2, num2, 255)))
				{
					g.FillRectangle(blackBrush, bounds.X + 4, bounds.Y + 4, num + 2, bounds.Height - 7);
					g.FillRectangle(brush, bounds.X + 5, bounds.Y + 5, num, bounds.Height - 9);
				}
				num2 += num3;
			}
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

	public virtual int GetPreferredWidth(TreeTableViewNode node, int nColumnIndex, Graphics g)
	{
		return _preferredWidth;
	}

	public virtual string GetStringRepresentation(TreeTableViewNode node, int nColumnIndex)
	{
		return string.Empty;
	}
}
