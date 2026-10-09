using System;
using System.ComponentModel;
using System.Drawing;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class MultiLineTextBoxTreeTableViewEditor : ITreeTableViewEditor2, ITreeTableViewEditor
{
	private static ITreeTableViewEditor s_textBox = new MultiLineTextBoxTreeTableViewEditor();

	public static ITreeTableViewEditor TextBox => s_textBox;

	public virtual object AcceptEdit(TreeTableViewNode node, Control control)
	{
		if (control.Tag is Type)
		{
			return ConvertFromString(control.Text, (Type)control.Tag);
		}
		return null;
	}

	public virtual Control BeginEdit(TreeTableViewNode node, int nModelColumnIndex, char cImmediate, ref bool bEditComplete)
	{
		if (node == null)
		{
			throw new ArgumentNullException("node");
		}
		TreeTableView view = node.View;
		if (view == null)
		{
			throw new ArgumentException("The node is not associated with a view.");
		}
		object obj = node.CellValues[nModelColumnIndex];
		HorizontalAlignment textAlign = view.Columns2[nModelColumnIndex].TextAlign;
		Rectangle bounds = node.GetBounds(nModelColumnIndex, CellBoundsPortion.Editable);
		bounds.Height *= 4;
		TextBox textBox = new TextBox
		{
			BackColor = view.BackColor,
			BorderStyle = BorderStyle.FixedSingle,
			Bounds = bounds,
			Font = view.Font,
			ForeColor = view.ForeColor,
			Multiline = true,
			ScrollBars = ScrollBars.Both,
			Text = ((cImmediate == '\0') ? ConvertToString(obj) : cImmediate.ToString()),
			TextAlign = textAlign,
			Tag = obj?.GetType()
		};
		if (cImmediate == '\0')
		{
			textBox.SelectAll();
			return textBox;
		}
		textBox.Select(1, 0);
		return textBox;
	}

	protected virtual object ConvertFromString(string stText, Type type)
	{
		if (stText != null)
		{
			TypeConverter converter = TypeDescriptor.GetConverter(type);
			if (converter != null && converter.CanConvertFrom(typeof(string)))
			{
				return converter.ConvertFromString(stText);
			}
		}
		return null;
	}

	protected virtual string ConvertToString(object value)
	{
		if (value != null)
		{
			TypeConverter converter = TypeDescriptor.GetConverter(value);
			if (converter != null && converter.CanConvertTo(typeof(string)))
			{
				return converter.ConvertToString(value);
			}
		}
		return null;
	}

	public long GetPositionOffset(Control control)
	{
		TextBox obj = (TextBox)control;
		int selectionStart = obj.SelectionStart;
		int selectionLength = obj.SelectionLength;
		return ControlPositionHelper.CombinePosition(selectionStart, selectionLength);
	}

	public virtual bool OneClickEdit(TreeTableViewNode node, int nColumnIndex)
	{
		return false;
	}

	public void SetPositionOffset(long lPositionOffset, Control control)
	{
		int nOffset = 0;
		int nLength = 0;
		ControlPositionHelper.SplitPosition(lPositionOffset, out nOffset, out nLength);
		((TextBox)control).Select(nOffset, nLength);
	}
}
