using System;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class GenericCellTreeTableViewEditor : ITreeTableViewEditor
{
	private bool _bSilent;

	private static ITreeTableViewEditor s_prompt = new GenericCellTreeTableViewEditor(bSilent: false);

	private static ITreeTableViewEditor s_silent = new GenericCellTreeTableViewEditor(bSilent: true);

	public static ITreeTableViewEditor Prompt => s_prompt;

	public static ITreeTableViewEditor Silent => s_silent;

	public GenericCellTreeTableViewEditor(bool bSilent)
	{
		_bSilent = bSilent;
	}

	public object AcceptEdit(TreeTableViewNode node, Control control)
	{
		GenericCellTreeTableViewCellData genericCellTreeTableViewCellData = (GenericCellTreeTableViewCellData)control.Tag;
		if (genericCellTreeTableViewCellData.Type == GenericCellDataType.FixedChoice)
		{
			if (genericCellTreeTableViewCellData is FixedChoiceCellTreeTableViewCellData fixedChoiceCellTreeTableViewCellData)
			{
				return new FixedChoiceCellTreeTableViewCellData(((ComboBox)control).SelectedIndex, fixedChoiceCellTreeTableViewCellData.Items);
			}
		}
		else if (genericCellTreeTableViewCellData.Type == GenericCellDataType.Range32 && genericCellTreeTableViewCellData is Range32CellTreeTableViewCellData range32CellTreeTableViewCellData)
		{
			string stValue = ((TextBox)control).Text;
			if (!range32CellTreeTableViewCellData.Validate(stValue))
			{
				if (!_bSilent)
				{
					throw new Range32CellOutOfRangeException(stValue, range32CellTreeTableViewCellData.Min, range32CellTreeTableViewCellData.Max);
				}
				stValue = range32CellTreeTableViewCellData.Trim(stValue);
			}
			return new Range32CellTreeTableViewCellData(stValue, range32CellTreeTableViewCellData.Min, range32CellTreeTableViewCellData.Max, range32CellTreeTableViewCellData.Signed, range32CellTreeTableViewCellData.Converter);
		}
		return null;
	}

	public Control BeginEdit(TreeTableViewNode node, int nModelColumnIndex, char cImmediate, ref bool bEditComplete)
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
		if (!(node.CellValues[nModelColumnIndex] is GenericCellTreeTableViewCellData genericCellTreeTableViewCellData))
		{
			throw new ArgumentException("The node does not contain GenericCellTreeTableViewCellData.");
		}
		if (genericCellTreeTableViewCellData.Type == GenericCellDataType.FixedChoice)
		{
			if (genericCellTreeTableViewCellData is FixedChoiceCellTreeTableViewCellData fixedChoiceCellTreeTableViewCellData)
			{
				_ = view.Columns2[nModelColumnIndex].TextAlign;
				ComboBox comboBox = new ComboBox
				{
					BackColor = view.BackColor,
					Bounds = node.GetBounds(nModelColumnIndex, CellBoundsPortion.Editable),
					DropDownStyle = ComboBoxStyle.DropDownList,
					Font = view.Font,
					ForeColor = view.ForeColor,
					IntegralHeight = true,
					Sorted = false
				};
				foreach (object item in fixedChoiceCellTreeTableViewCellData.Items)
				{
					comboBox.Items.Add(item.ToString());
				}
				comboBox.SelectedIndex = fixedChoiceCellTreeTableViewCellData.Selection;
				comboBox.Tag = fixedChoiceCellTreeTableViewCellData;
				return comboBox;
			}
		}
		else if (genericCellTreeTableViewCellData.Type == GenericCellDataType.Range32 && genericCellTreeTableViewCellData is Range32CellTreeTableViewCellData range32CellTreeTableViewCellData)
		{
			HorizontalAlignment textAlign = view.Columns2[nModelColumnIndex].TextAlign;
			TextBox textBox = new TextBox
			{
				BackColor = view.BackColor,
				BorderStyle = BorderStyle.FixedSingle,
				Bounds = node.GetBounds(nModelColumnIndex, CellBoundsPortion.Editable),
				Font = view.Font,
				ForeColor = view.ForeColor,
				Text = ((cImmediate == '\0') ? ConvertToString(range32CellTreeTableViewCellData) : cImmediate.ToString()),
				TextAlign = textAlign,
				Tag = range32CellTreeTableViewCellData
			};
			if (cImmediate == '\0')
			{
				textBox.SelectAll();
				return textBox;
			}
			textBox.Select(1, 0);
			return textBox;
		}
		return null;
	}

	protected string ConvertToString(object value)
	{
		if (!(value is GenericCellTreeTableViewCellData genericCellTreeTableViewCellData))
		{
			return string.Empty;
		}
		return genericCellTreeTableViewCellData.ToString();
	}

	public bool OneClickEdit(TreeTableViewNode node, int nColumnIndex)
	{
		return false;
	}
}
