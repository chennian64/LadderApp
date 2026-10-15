using System.Drawing;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.CFCEditor;

internal class WatchBoxTreeTableViewRenderer : LabelTreeTableViewRenderer
{
	private static ITreeTableViewRenderer s_WatchBoxLabel = new WatchBoxTreeTableViewRenderer();

	private static Color s_WatchBoxBackgroundColor = Color.White;

	private static int s_WatchBoxHeight = 16;

	public static ITreeTableViewRenderer WatchBoxLabel => s_WatchBoxLabel;

	private WatchBoxTreeTableViewRenderer()
		: base(bPathEllipses: false)
	{
	}

	public override void DrawCell(TreeTableViewNode node, int nModelColumnIndex, Graphics g)
	{
		ParameterNode parameterNode = node.View.GetModelNode(node) as ParameterNode;
		if (parameterNode != null && !node.CellValues[nModelColumnIndex].Equals(parameterNode.GetValue(nModelColumnIndex)))
		{
			node.View.Model.RaiseChanged(new TreeTableModelEventArgs(node.View.GetModelNode(node.Parent), node.Index, node.View.GetModelNode(node)));
		}
		base.DrawCell(node, nModelColumnIndex, g);
		if (nModelColumnIndex != 2)
		{
			return;
		}
		if (node.View.Model is ParameterModel)
		{
			_ = (node.View.Model as ParameterModel).Presenter;
		}
		if (parameterNode != null)
		{
			int textWidth = GetTextWidth(node, nModelColumnIndex, g);
			Rectangle bounds = node.GetBounds(nModelColumnIndex, CellBoundsPortion.CellLabel);
			string preparedString = parameterNode.PreparedString;
			Point point = new Point(bounds.Left + ((textWidth > 0) ? (textWidth + 3) : 3), bounds.Top + 2);
			Point location = new Point(bounds.Left + 8 + textWidth + (int)g.MeasureString(preparedString, node.View.Font).Width, bounds.Top);
			g.DrawString(preparedString, node.View.Font, Brushes.Black, point);
			if (parameterNode.WatchBox != null)
			{
				parameterNode.WatchBox.Location = location;
				parameterNode.WatchBox.Paint(g, s_WatchBoxHeight, s_WatchBoxBackgroundColor);
			}
		}
	}

	private Rectangle GetBoundsValue(TreeTableViewNode node, int nModelColumnIndex, Graphics g)
	{
		int textWidth = GetTextWidth(node, nModelColumnIndex, g);
		Rectangle bounds = node.GetBounds(nModelColumnIndex, CellBoundsPortion.CellLabel);
		if (nModelColumnIndex != 2)
		{
			return bounds;
		}
		if (textWidth == 0)
		{
			return bounds;
		}
		return new Rectangle(bounds.Left, bounds.Top, textWidth + 5, bounds.Height);
	}

	private Rectangle GetBoundsPreparedValue(TreeTableViewNode node, int nModelColumnIndex, Graphics g)
	{
		ParameterNode parameterNode = node.View.GetModelNode(node) as ParameterNode;
		Rectangle bounds = node.GetBounds(nModelColumnIndex, CellBoundsPortion.CellLabel);
		if (nModelColumnIndex != 2)
		{
			return bounds;
		}
		if (parameterNode != null)
		{
			int num = (int)g.MeasureString(parameterNode.PreparedString, node.View.Font).Width;
			if (num == 0)
			{
				return Rectangle.Empty;
			}
			return new Rectangle(GetBoundsValue(node, nModelColumnIndex, g).Left + 3, bounds.Top, num + 5, bounds.Height);
		}
		return Rectangle.Empty;
	}

	private int GetTextWidth(TreeTableViewNode node, int nColumnIndex, Graphics g)
	{
		string text = ConvertToString(node.CellValues[nColumnIndex]);
		return (int)g.MeasureString(text, node.View.Font).Width;
	}

	public override Rectangle GetEditableArea(TreeTableViewNode node, int nColumnIndex, Graphics g)
	{
		Rectangle editableArea = base.GetEditableArea(node, nColumnIndex, g);
		if (nColumnIndex != 2)
		{
			return editableArea;
		}
		if (node.View.GetModelNode(node) is ParameterNode parameterNode)
		{
			if (parameterNode.WatchBox == null)
			{
				return editableArea;
			}
			int textWidth = GetTextWidth(node, nColumnIndex, g);
			editableArea.Width = ((textWidth > 0) ? (textWidth + 5) : 0);
		}
		return editableArea;
	}

	public override int GetPreferredWidth(TreeTableViewNode node, int nColumnIndex, Graphics g)
	{
		int preferredWidth = base.GetPreferredWidth(node, nColumnIndex, g);
		if (nColumnIndex != 2)
		{
			return preferredWidth;
		}
		if (node.View.GetModelNode(node) is ParameterNode parameterNode)
		{
			int width = GetBoundsPreparedValue(node, nColumnIndex, g).Width;
			if (parameterNode.WatchBox == null)
			{
				return preferredWidth + width;
			}
			int textWidth = GetTextWidth(node, nColumnIndex, g);
			if (parameterNode.WatchBox.Size == Size.Empty)
			{
				parameterNode.WatchBox.Paint(g, s_WatchBoxHeight, s_WatchBoxBackgroundColor);
			}
			return textWidth + parameterNode.WatchBox.Size.Width + 5 + width + preferredWidth;
		}
		return preferredWidth;
	}
}
