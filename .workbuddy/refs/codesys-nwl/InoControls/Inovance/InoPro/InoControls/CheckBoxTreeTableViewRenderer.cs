using System;
using System.Drawing;
using System.Windows.Forms;
using System.Windows.Forms.VisualStyles;
using _3S.CoDeSys.UtilitiesContrib;

namespace Inovance.InoPro.InoControls;

public class CheckBoxTreeTableViewRenderer : SmallImageBasedTreeTableViewRenderer
{
	private bool _bConsiderReadOnly;

	private static ITreeTableViewRenderer s_checkBox = new CheckBoxTreeTableViewRenderer();

	private static ITreeTableViewRenderer s_checkBoxWithReadOnly = new CheckBoxTreeTableViewRenderer(bConsiderReadOnly: true);

	private static Image s_checkedImage = ResourceHelper.LoadBitmap(typeof(TreeTableView), "Inovance.InoPro.InoControls.Images.Checked.bmp", Point.Empty);

	private static Image s_uncheckedImage = ResourceHelper.LoadBitmap(typeof(TreeTableView), "Inovance.InoPro.InoControls.Images.Unchecked.bmp", Point.Empty);

	public static ITreeTableViewRenderer CheckBox => s_checkBox;

	public static ITreeTableViewRenderer CheckBoxWithReadOnly => s_checkBoxWithReadOnly;

	public CheckBoxTreeTableViewRenderer()
	{
	}

	public CheckBoxTreeTableViewRenderer(bool bConsiderReadOnly)
		: this()
	{
		_bConsiderReadOnly = bConsiderReadOnly;
	}

	public override void DrawCell(TreeTableViewNode node, int nColumnIndex, Graphics g)
	{
		if (node == null)
		{
			throw new ArgumentNullException("node");
		}
		object obj = node.CellValues[nColumnIndex];
		Rectangle bounds = node.GetBounds(nColumnIndex, CellBoundsPortion.CellLabel);
		if (obj is bool || obj is CheckBoxState)
		{
			bool flag = false;
			if (_bConsiderReadOnly)
			{
				flag = node.View.ReadOnly;
				if (!flag && node.View != null)
				{
					ITreeTableNode modelNode = node.View.GetModelNode(node);
					if (modelNode != null)
					{
						flag |= !modelNode.IsEditable(nColumnIndex);
					}
				}
			}
			CheckBoxState state = CheckBoxState.UncheckedDisabled;
			if (obj is bool)
			{
				state = ((!(bool)obj) ? ((!flag) ? CheckBoxState.UncheckedNormal : CheckBoxState.UncheckedDisabled) : (flag ? CheckBoxState.CheckedDisabled : CheckBoxState.CheckedNormal));
			}
			else if (obj is CheckBoxState)
			{
				state = (CheckBoxState)obj;
			}
			Size glyphSize = CheckBoxRenderer.GetGlyphSize(g, state);
			Point glyphLocation = new Point(bounds.Left + (bounds.Width - glyphSize.Width) / 2, bounds.Top + (bounds.Height - glyphSize.Height) / 2);
			CheckBoxRenderer.DrawCheckBox(g, glyphLocation, state);
		}
		else
		{
			base.DrawCell(node, nColumnIndex, g);
		}
	}

	protected override Image GetImageByValue(object value)
	{
		if (!(bool)value)
		{
			return s_uncheckedImage;
		}
		return s_checkedImage;
	}

	public override int GetPreferredWidth(TreeTableViewNode node, int nColumnIndex, Graphics g)
	{
		return s_checkedImage.Width;
	}

	protected override bool IsValidValue(object value)
	{
		if (!(value is bool))
		{
			return value is CheckBoxState;
		}
		return true;
	}
}
