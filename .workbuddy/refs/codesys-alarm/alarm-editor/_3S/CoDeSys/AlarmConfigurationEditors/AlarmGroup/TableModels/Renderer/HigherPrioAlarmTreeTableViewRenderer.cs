using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels.Editor;
using _3S.CoDeSys.AlarmConfigurationEditors.Common.Renderer;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels.Renderer;

internal sealed class HigherPrioAlarmTreeTableViewRenderer : ProblemIndicatingTreeTableViewRenderer
{
	private AlarmTreeTableModel _tableModel;

	internal HigherPrioAlarmTreeTableViewRenderer(AlarmTreeTableModel tableModel, int iMinWidth)
		: base(iMinWidth, bDisabled: false)
	{
		_tableModel = tableModel;
	}

	protected override bool ExistsProblem(TreeTableViewNode node, int nColumnIndex)
	{
		if (node.CellValues[nColumnIndex] is string)
		{
			string text = (string)node.CellValues[nColumnIndex];
			if (string.IsNullOrEmpty(text))
			{
				return false;
			}
			return FindAlarm(text) == null;
		}
		return true;
	}

	public override void DrawCell(TreeTableViewNode node, int nColumnIndex, Graphics g)
	{
		if (node == null || g == null)
		{
			return;
		}
		TreeTableView view = node.View;
		if (view == null)
		{
			return;
		}
		string text = node.CellValues[nColumnIndex] as string;
		if (string.IsNullOrEmpty(text))
		{
			return;
		}
		Rectangle bounds = node.GetBounds(nColumnIndex, CellBoundsPortion.CellLabel);
		using (Brush brush = GetForeColorBrush(node, nColumnIndex))
		{
			IAlarm val = FindAlarm(text);
			if (val == null)
			{
				string stText = ConvertToString(text);
				stText = ProblemIndicatingTreeTableViewRenderer.GetTruncatedText(stText, bounds.Width, view.Font);
				g.DrawString(stText, view.Font, brush, bounds.Left, bounds.Top);
			}
			else
			{
				int width = TextRenderer.MeasureText(val.ID, view.Font).Width;
				int iMaxLengthDetails = 0;
				try
				{
					iMaxLengthDetails = TextRenderer.MeasureText(((IConfigurable)val.ObservationType).Details, view.Font).Width;
				}
				catch (IncompleteConfigurationException)
				{
				}
				TabularComboBox.DrawAlarm(val, g, bounds, brush, view.Font, width, iMaxLengthDetails);
			}
		}
		DrawCellProblemIndicating(node, nColumnIndex, g);
	}

	protected override string ConvertToString(object value)
	{
		if (!(value is string text))
		{
			return string.Empty;
		}
		if (FindAlarm(text) == null)
		{
			return string.Format(Strings.ReferencedAlarmNotFound_Error, text);
		}
		return text;
	}

	private IAlarm FindAlarm(string stID)
	{
		IAlarm result = null;
		AlarmTreeTableNode[] nodes = _tableModel.Nodes;
		bool flag = false;
		int num = 0;
		while (!flag && num < nodes.Length)
		{
			IAlarm alarm = nodes[num].Alarm;
			if (alarm != null && stID.Equals(alarm.ID))
			{
				flag = true;
				result = alarm;
			}
			if (!flag)
			{
				num++;
			}
		}
		return result;
	}
}
