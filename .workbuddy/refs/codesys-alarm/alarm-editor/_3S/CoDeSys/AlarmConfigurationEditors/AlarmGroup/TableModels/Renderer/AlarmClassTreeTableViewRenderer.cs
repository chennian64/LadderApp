using System.Drawing;
using _3S.CoDeSys.AlarmConfigurationEditors.Common.Renderer;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels.Renderer;

internal sealed class AlarmClassTreeTableViewRenderer : ProblemIndicatingTreeTableViewRenderer
{
	internal AlarmClassTreeTableViewRenderer(int iMinWidth, bool bDisabled)
		: base(iMinWidth, bDisabled)
	{
	}

	protected override bool ExistsProblem(TreeTableViewNode node, int nColumnIndex)
	{
		if (!(node.CellValues[nColumnIndex] is IAlarmClassAdapter alarmClassAdapter))
		{
			return true;
		}
		return !alarmClassAdapter.Available;
	}

	public override void DrawCell(TreeTableViewNode node, int nColumnIndex, Graphics g)
	{
		if (node == null || g == null)
		{
			return;
		}
		TreeTableView view = node.View;
		if (view == null || !(node.CellValues[nColumnIndex] is IAlarmClassAdapter alarmClassAdapter))
		{
			return;
		}
		Rectangle bounds = node.GetBounds(nColumnIndex, CellBoundsPortion.CellLabel);
		Icon icon = null;
		if (!ExistsProblem(node, nColumnIndex))
		{
			icon = alarmClassAdapter.Icon;
		}
		using (Brush brush = GetForeColorBrush(node, nColumnIndex))
		{
			string truncatedText = GetTruncatedText(view, node, nColumnIndex, bounds.Width);
			if (icon == null)
			{
				g.DrawString(truncatedText, view.Font, brush, bounds.Left, bounds.Top);
			}
			else
			{
				_ = icon.Size;
				g.DrawIcon(icon, bounds.Left, bounds.Top);
				g.DrawString(truncatedText, view.Font, brush, bounds.Left + icon.Size.Width, bounds.Top);
			}
		}
		DrawCellProblemIndicating(node, nColumnIndex, g);
	}

	protected override string ConvertToString(object value)
	{
		if (!(value is IAlarmClassAdapter alarmClassAdapter))
		{
			return base.ConvertToString(value);
		}
		return alarmClassAdapter.Name;
	}
}
