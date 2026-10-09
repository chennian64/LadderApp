using System;
using System.Collections.Generic;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls;

public class InputHelpComboBoxTreeTableViewEditor : ITreeTableViewEditor
{
	private AutoCompleteStringCollection _autoComplete = new AutoCompleteStringCollection();

	private LDictionary<string, object> _dictText2DataMap = new LDictionary<string, object>();

	private static object s_workaroundMarkerObject = new object();

	public InputHelpComboBoxTreeTableViewEditor(IEnumerable<InputHelpComboBoxTreeTableViewEditorData> inputHelpData)
	{
		if (inputHelpData == null)
		{
			throw new ArgumentNullException("inputHelpData");
		}
		foreach (InputHelpComboBoxTreeTableViewEditorData inputHelpDatum in inputHelpData)
		{
			_autoComplete.Add(inputHelpDatum.Text);
			_dictText2DataMap[inputHelpDatum.Text] = inputHelpDatum.Tag;
		}
	}

	public virtual object AcceptEdit(TreeTableViewNode node, Control control)
	{
		if (_dictText2DataMap.TryGetValue(control.Text, out var value))
		{
			return value;
		}
		return control.Text;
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
		return BeginEdit(node.CellValues[nModelColumnIndex], node.GetBounds(nModelColumnIndex, CellBoundsPortion.Editable), view.BackColor, view.ForeColor, view.Font, nModelColumnIndex, cImmediate, ref bEditComplete);
	}

	public virtual Control BeginEdit(object value, Rectangle bounds, Color backColor, Color foreColor, Font font, int nColumnIndex, char cImmediate, ref bool bEditComplete)
	{
		ComboBox comboBox = new ComboBox
		{
			BackColor = backColor,
			Bounds = bounds,
			Font = font,
			ForeColor = foreColor,
			IntegralHeight = true,
			AutoCompleteMode = AutoCompleteMode.SuggestAppend,
			AutoCompleteCustomSource = _autoComplete,
			AutoCompleteSource = AutoCompleteSource.CustomSource
		};
		foreach (string item in _autoComplete)
		{
			comboBox.Items.Add(item);
		}
		if (cImmediate != 0)
		{
			comboBox.SelectedText = cImmediate.ToString();
			comboBox.Tag = s_workaroundMarkerObject;
			comboBox.PreviewKeyDown += cb_PreviewKeyDown;
			comboBox.HandleDestroyed += cb_HandleDestroyed;
			return comboBox;
		}
		comboBox.SelectedText = (string)value;
		return comboBox;
	}

	private void cb_HandleDestroyed(object sender, EventArgs e)
	{
		ComboBox comboBox = (ComboBox)sender;
		if (comboBox.Tag == s_workaroundMarkerObject)
		{
			comboBox.HandleDestroyed -= cb_HandleDestroyed;
			comboBox.PreviewKeyDown -= cb_PreviewKeyDown;
		}
	}

	private void cb_PreviewKeyDown(object sender, PreviewKeyDownEventArgs e)
	{
		ComboBox obj = (ComboBox)sender;
		obj.SelectionStart = obj.Text.Length;
		obj.SelectionLength = 0;
		obj.Tag = null;
		obj.PreviewKeyDown -= cb_PreviewKeyDown;
		obj.HandleDestroyed -= cb_HandleDestroyed;
	}

	public bool OneClickEdit(TreeTableViewNode node, int nColumnIndex)
	{
		return false;
	}
}
