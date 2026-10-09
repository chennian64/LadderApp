using System;
using System.ComponentModel;
using System.Drawing;
using System.Drawing.Text;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class LabelTreeTableViewRenderer : ITreeTableViewRenderer
{
	protected bool _bConsiderReadOnly;

	private bool _bPathEllipses;

	protected StringFormat _centerFormat;

	protected StringFormat _leftFormat;

	protected StringFormat _rightFormat;

	private static readonly int MAX_STRING_LENGTH = 4096;

	private static ITreeTableViewRenderer s_normalString = new LabelTreeTableViewRenderer(bPathEllipses: false);

	private static ITreeTableViewRenderer s_normalStringWithReadOnly = new LabelTreeTableViewRenderer(bPathEllipses: false, bConsiderReadOnly: true);

	private static ITreeTableViewRenderer s_pathString = new LabelTreeTableViewRenderer(bPathEllipses: true);

	private static ITreeTableViewRenderer s_pathStringWithReadOnly = new LabelTreeTableViewRenderer(bPathEllipses: true, bConsiderReadOnly: true);

	public static ITreeTableViewRenderer NormalString => s_normalString;

	public static ITreeTableViewRenderer NormalStringWithReadOnly => s_normalStringWithReadOnly;

	public static ITreeTableViewRenderer PathString => s_pathString;

	public static ITreeTableViewRenderer PathStringWithReadOnly => s_pathStringWithReadOnly;

	public LabelTreeTableViewRenderer(bool bPathEllipses)
	{
		_bPathEllipses = bPathEllipses;
		_leftFormat = new StringFormat(StringFormat.GenericDefault);
		_leftFormat.Alignment = StringAlignment.Near;
		_leftFormat.FormatFlags = StringFormatFlags.MeasureTrailingSpaces | StringFormatFlags.NoWrap;
		_leftFormat.HotkeyPrefix = HotkeyPrefix.None;
		_leftFormat.LineAlignment = StringAlignment.Center;
		_leftFormat.Trimming = (_bPathEllipses ? StringTrimming.EllipsisPath : StringTrimming.EllipsisCharacter);
		_centerFormat = new StringFormat(StringFormat.GenericDefault);
		_centerFormat.Alignment = StringAlignment.Center;
		_centerFormat.FormatFlags = StringFormatFlags.MeasureTrailingSpaces | StringFormatFlags.NoWrap;
		_centerFormat.HotkeyPrefix = HotkeyPrefix.None;
		_centerFormat.LineAlignment = StringAlignment.Center;
		_centerFormat.Trimming = (_bPathEllipses ? StringTrimming.EllipsisPath : StringTrimming.EllipsisCharacter);
		_rightFormat = new StringFormat(StringFormat.GenericDefault);
		_rightFormat.Alignment = StringAlignment.Far;
		_rightFormat.FormatFlags = StringFormatFlags.MeasureTrailingSpaces | StringFormatFlags.NoWrap;
		_rightFormat.HotkeyPrefix = HotkeyPrefix.None;
		_rightFormat.LineAlignment = StringAlignment.Center;
		_rightFormat.Trimming = (_bPathEllipses ? StringTrimming.EllipsisPath : StringTrimming.EllipsisCharacter);
	}

	public LabelTreeTableViewRenderer(bool bPathEllipses, bool bConsiderReadOnly)
		: this(bPathEllipses)
	{
		_bConsiderReadOnly = bConsiderReadOnly;
	}

	protected virtual string ConvertToString(object value)
	{
		if (value is string)
		{
			return (string)value;
		}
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

	public virtual void DrawCell(TreeTableViewNode node, int nModelColumnIndex, Graphics g)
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
		string text = ConvertToString(node.CellValues[nModelColumnIndex]);
		if (text == null)
		{
			return;
		}
		bool flag = false;
		if (_bConsiderReadOnly)
		{
			flag = node.View.ReadOnly;
			if (!flag && node.View != null)
			{
				ITreeTableNode modelNode = node.View.GetModelNode(node);
				if (modelNode != null)
				{
					flag |= !modelNode.IsEditable(nModelColumnIndex);
				}
			}
		}
		text = text.Replace("\r\n", "  ").Replace("\r", "  ").Replace("\n", "  ");
		StringFormat stringFormat = GetStringFormat(view, nModelColumnIndex);
		Rectangle bounds = node.GetBounds(nModelColumnIndex, CellBoundsPortion.CellLabel);
		bounds.X += 2;
		bounds.Width -= 2;
		using (Brush brush = GetBackColorBrush(node, nModelColumnIndex))
		{
			g.FillRectangle(brush, bounds);
		}
		using Brush brush2 = (flag ? GetReadOnlyForeColorBrush(node, nModelColumnIndex) : GetForeColorBrush(node, nModelColumnIndex));
		using Font font = new Font(view.Font, GetFontStyle(node, nModelColumnIndex));
		if (text.Length > MAX_STRING_LENGTH)
		{
			text = text.Substring(0, MAX_STRING_LENGTH);
		}
		if (brush2 is SolidBrush)
		{
			TextFormatFlags textFormatFlags = TextFormatFlags.EndEllipsis | TextFormatFlags.NoPrefix | TextFormatFlags.SingleLine | TextFormatFlags.VerticalCenter;
			if (_bPathEllipses)
			{
				textFormatFlags |= TextFormatFlags.PathEllipsis;
			}
			switch (stringFormat.Alignment)
			{
			case StringAlignment.Near:
				textFormatFlags |= TextFormatFlags.Default;
				break;
			case StringAlignment.Center:
				textFormatFlags |= TextFormatFlags.HorizontalCenter;
				break;
			case StringAlignment.Far:
				textFormatFlags |= TextFormatFlags.Right;
				break;
			}
			System.Windows.Forms.TextRenderer.DrawText(g, text, font, bounds, ((SolidBrush)brush2).Color, Color.Transparent, textFormatFlags);
		}
		else
		{
			g.DrawString(text, font, brush2, bounds, stringFormat);
		}
	}

	protected virtual Brush GetBackColorBrush(TreeTableViewNode node, int nColumnIndex)
	{
		return new SolidBrush(Color.Transparent);
	}

	public virtual Rectangle GetEditableArea(TreeTableViewNode node, int nModelColumnIndex, Graphics g)
	{
		if (node == null)
		{
			throw new ArgumentNullException("node");
		}
		return node.GetBounds(nModelColumnIndex, CellBoundsPortion.CellLabel);
	}

	protected virtual FontStyle GetFontStyle(TreeTableViewNode node, int nColumnIndex)
	{
		return FontStyle.Regular;
	}

	protected virtual Brush GetForeColorBrush(TreeTableViewNode node, int nColumnIndex)
	{
		return new SolidBrush(node.View.ForeColor);
	}

	public virtual int GetPreferredWidth(TreeTableViewNode node, int nColumnIndex, Graphics g)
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
		string stringForPreferredWidth = GetStringForPreferredWidth(node, nColumnIndex);
		int num = 0;
		if (!string.IsNullOrEmpty(stringForPreferredWidth))
		{
			GetStringFormat(view, nColumnIndex);
			using (Font font = new Font(view.Font, GetFontStyle(node, nColumnIndex)))
			{
				num = System.Windows.Forms.TextRenderer.MeasureText(stringForPreferredWidth, font).Width;
			}
			return num + 2;
		}
		return 2;
	}

	protected virtual Brush GetReadOnlyForeColorBrush(TreeTableViewNode node, int nColumnIndex)
	{
		return new SolidBrush(SystemColors.GrayText);
	}

	protected virtual StringFormat GetStringFormat(TreeTableView view, int nModelColumnIndex)
	{
		if (view == null)
		{
			throw new ArgumentNullException("view");
		}
		return view.Columns2[nModelColumnIndex].TextAlign switch
		{
			HorizontalAlignment.Right => _rightFormat, 
			HorizontalAlignment.Center => _centerFormat, 
			_ => _leftFormat, 
		};
	}

	protected virtual string GetStringForPreferredWidth(TreeTableViewNode node, int nModelColumnIndex)
	{
		string text = ConvertToString(node.CellValues[nModelColumnIndex]);
		if (string.IsNullOrEmpty(text))
		{
			return text;
		}
		return text.Replace("\r\n", "  ").Replace("\r", "  ").Replace("\n", "  ");
	}

	public virtual string GetStringRepresentation(TreeTableViewNode node, int nModelColumnIndex)
	{
		if (node == null)
		{
			throw new ArgumentNullException("node");
		}
		return ConvertToString(node.CellValues[nModelColumnIndex]);
	}
}
