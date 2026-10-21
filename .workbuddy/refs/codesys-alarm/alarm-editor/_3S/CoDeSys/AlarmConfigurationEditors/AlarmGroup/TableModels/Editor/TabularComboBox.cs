using System;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.AlarmConfigurationEditors.Common.Renderer;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels.Editor;

internal sealed class TabularComboBox : IconComboBox
{
	private static readonly Pen LINE_PEN;

	internal const int ICON_WIDTH = 16;

	static TabularComboBox()
	{
		LINE_PEN = new Pen(new SolidBrush(Color.LightGray));
	}

	internal int GetMaxWithID(Font font)
	{
		int num = 0;
		for (int i = 0; i < base.Items.Count; i++)
		{
			if (base.Items[i] is IconComboBoxItem iconComboBoxItem)
			{
				object tag = iconComboBoxItem.Tag;
				IAlarm val = (IAlarm)((tag is IAlarm) ? tag : null);
				if (val != null)
				{
					num = Math.Max(num, TextRenderer.MeasureText(val.ID, font).Width);
				}
			}
		}
		return num;
	}

	internal int GetMaxWithDetails(Font font)
	{
		int num = 0;
		for (int i = 0; i < base.Items.Count; i++)
		{
			if (!(base.Items[i] is IconComboBoxItem iconComboBoxItem))
			{
				continue;
			}
			object tag = iconComboBoxItem.Tag;
			IAlarm val = (IAlarm)((tag is IAlarm) ? tag : null);
			if (val != null)
			{
				try
				{
					num = Math.Max(num, TextRenderer.MeasureText(((IConfigurable)val.ObservationType).Details, font).Width);
				}
				catch (IncompleteConfigurationException)
				{
				}
			}
		}
		return num;
	}

	protected override void OnDrawItem(DrawItemEventArgs ea)
	{
		ea.DrawBackground();
		ea.DrawFocusRectangle();
		Rectangle bounds = ea.Bounds;
		SolidBrush brush = new SolidBrush(ea.ForeColor);
		int maxWithID = GetMaxWithID(ea.Font);
		int maxWithDetails = GetMaxWithDetails(ea.Font);
		if (-1 == ea.Index)
		{
			ea.Graphics.DrawString(Text, ea.Font, brush, bounds.Left, bounds.Top);
			return;
		}
		if (!(base.Items[ea.Index] is IconComboBoxItem iconComboBoxItem))
		{
			ea.Graphics.DrawString(base.Items[ea.Index].ToString(), ea.Font, brush, bounds.Left, bounds.Top);
			return;
		}
		if (iconComboBoxItem.Icon == null)
		{
			ea.Graphics.DrawString(iconComboBoxItem.Text, ea.Font, brush, bounds.Left, bounds.Top);
			return;
		}
		object tag = iconComboBoxItem.Tag;
		IAlarm val = (IAlarm)((tag is IAlarm) ? tag : null);
		if (val == null)
		{
			ea.Graphics.DrawString(iconComboBoxItem.Text, ea.Font, brush, bounds.Left + iconComboBoxItem.Icon.Size.Width, bounds.Top);
		}
		else
		{
			DrawAlarm(val, ea.Graphics, bounds, brush, ea.Font, maxWithID, maxWithDetails);
		}
	}

	internal static void DrawAlarm(IAlarm alarm, Graphics graphics, Rectangle bounds, Brush brush, Font font, int iMaxLengthID, int iMaxLengthDetails)
	{
		Icon icon = AlarmTreeTableModel.DetermineIcon(alarm.ObservationType);
		if (icon != null)
		{
			graphics.DrawIcon(icon, bounds.Left, bounds.Top);
		}
		int num = bounds.Left + 16 + 2;
		if (num >= bounds.Left + bounds.Width)
		{
			return;
		}
		graphics.DrawLine(LINE_PEN, num, bounds.Top, num, bounds.Bottom);
		num += 2;
		string text = null;
		graphics.DrawString(alarm.ID, font, brush, num, bounds.Top);
		num += iMaxLengthID + 2;
		if (num >= bounds.Left + bounds.Width)
		{
			return;
		}
		graphics.DrawLine(LINE_PEN, num, bounds.Top, num, bounds.Bottom);
		num += 2;
		try
		{
			int num2 = bounds.Left + bounds.Width - num;
			text = ((IConfigurable)alarm.ObservationType).Details;
			text = ProblemIndicatingTreeTableViewRenderer.GetTruncatedText(text, num2, font);
			if (30 < num2)
			{
				graphics.DrawString(text, font, brush, num, bounds.Top);
			}
		}
		catch (IncompleteConfigurationException)
		{
		}
	}
}
