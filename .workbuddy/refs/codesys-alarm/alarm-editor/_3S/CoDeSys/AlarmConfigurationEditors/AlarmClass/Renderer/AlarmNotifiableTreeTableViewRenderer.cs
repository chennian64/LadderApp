using System;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.TableModels;
using _3S.CoDeSys.AlarmConfigurationEditors.Common.Renderer;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.Renderer;

internal sealed class AlarmNotifiableTreeTableViewRenderer : ColumnWidthPreservingTreeTableRenderer
{
	private int _iPreferredWidth;

	internal AlarmNotifiableTreeTableViewRenderer(int iPreferredWidth)
		: base(bPathEllipses: false)
	{
		_iPreferredWidth = iPreferredWidth;
	}

	public override int GetPreferredWidth(TreeTableViewNode node, int nColumnIndex, Graphics g)
	{
		if (node != null)
		{
			if (IsStoredColumnWidthAvailable(node, nColumnIndex))
			{
				return base.GetPreferredWidth(node, nColumnIndex, g);
			}
			string text = null;
			object obj = node.CellValues[nColumnIndex];
			IAlarmNotifiable val = (IAlarmNotifiable)((obj is IAlarmNotifiable) ? obj : null);
			if (val != null)
			{
				text = ((IConfigurable)val).Name;
			}
			if (string.IsNullOrEmpty(text) && _iPreferredWidth >= 0)
			{
				return _iPreferredWidth;
			}
			TreeTableView view = node.View;
			if (view != null)
			{
				base.GetStringFormat(view, nColumnIndex);
				using Font font = new Font(view.Font, base.GetFontStyle(node, nColumnIndex));
				return TextRenderer.MeasureText(text, font).Width + 2;
			}
		}
		return 0;
	}

	public override void DrawCell(TreeTableViewNode node, int nColumnIndex, Graphics g)
	{
		if (node == null)
		{
			throw new ArgumentNullException("node");
		}
		if (g == null)
		{
			throw new ArgumentNullException("g");
		}
		TreeTableView view = node.View;
		if (view == null)
		{
			throw new ArgumentException("The node is not associated with a view.");
		}
		object obj = node.CellValues[nColumnIndex];
		IAlarmNotifiable val = (IAlarmNotifiable)((obj is IAlarmNotifiable) ? obj : null);
		Rectangle bounds = node.GetBounds(nColumnIndex, CellBoundsPortion.CellLabel);
		if (val == null)
		{
			SolidBrush brush = new SolidBrush(Color.DarkGray);
			string truncatedText = ProblemIndicatingTreeTableViewRenderer.GetTruncatedText(Strings.AddNewNotificationActionHint_Text, bounds.Width, view.Font);
			g.DrawString(truncatedText, view.Font, brush, bounds.Left, bounds.Top);
			return;
		}
		Icon icon = AlarmNotificationTreeTableModel.DetermineIcon(val);
		SolidBrush brush2 = new SolidBrush(view.ForeColor);
		if (icon == null)
		{
			g.DrawString(((IConfigurable)val).Name, view.Font, brush2, bounds.Left, bounds.Top);
			return;
		}
		_ = icon.Size;
		g.DrawIcon(icon, bounds.Left, bounds.Top);
		g.DrawString(((IConfigurable)val).Name, view.Font, brush2, bounds.Left + icon.Size.Width, bounds.Top);
	}
}
