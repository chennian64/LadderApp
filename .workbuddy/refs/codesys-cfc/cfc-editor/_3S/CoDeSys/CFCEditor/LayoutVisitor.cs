#define DEBUG
using System;
using System.Collections;
using System.Diagnostics;
using System.Drawing;
using System.Linq;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.Components;

namespace _3S.CoDeSys.CFCEditor;

internal class LayoutVisitor : AbstractCFCItemVisitor
{
	private GfxEdAdapter _adapter;

	private Graphics _measurementGraphics;

	public LayoutVisitor(GfxEdAdapter adapter, Graphics measurementGraphics)
	{
		if (adapter == null)
		{
			throw new ArgumentNullException("adapter");
		}
		if (measurementGraphics == null)
		{
			throw new ArgumentNullException("measurementGraphics");
		}
		_adapter = adapter;
		_measurementGraphics = measurementGraphics;
	}

	protected override void DoActionFinal(ICFCElement item)
	{
		Guid guid = TypeGuidAttribute.FromObject((object)item).Guid;
		if (guid == APEnvironment.CFCBoxElementTypeGuid)
		{
			LayoutBoxElement(item);
		}
		else if (guid == APEnvironment.CFCComposerElementTypeGuid)
		{
			LayoutComposerSelectorElement(item);
		}
		else if (guid == APEnvironment.CFCSelectorElementTypeGuid)
		{
			LayoutComposerSelectorElement(item);
		}
		else
		{
			LayoutSimpleElement(item);
		}
	}

	protected override void DoActionFinal(ICFCPage item)
	{
		LayoutPageElement(item);
	}

	private void LayoutPageElement(ICFCPage page)
	{
		int num = ((ICFCItem)page).Bounds.Width;
		if (num <= 0)
		{
			num = OptionsHelper.DefaultPageWidth;
		}
		GfxCell cellForItem = _adapter.GetCellForItem(((ICFCItem)page.Name).Id);
		Debug.Assert(cellForItem != null);
		cellForItem.Location = _adapter.GridToPixel(new Point(0, 0));
		cellForItem.Size = new Size(num * _adapter.GridSize, _adapter.GridSize);
		GfxCell cellForItem2 = _adapter.GetCellForItem(((ICFCItem)page.Description).Id);
		Debug.Assert(cellForItem2 != null);
		cellForItem2.Location = _adapter.GridToPixel(new Point(0, 1));
		cellForItem2.Size = new Size(num * _adapter.GridSize, _adapter.GridSize);
	}

	private void LayoutBoxElement(ICFCElement element)
	{
		//IL_0321: Unknown result type (might be due to invalid IL or missing references)
		Debug.Assert(element != null);
		Debug.Assert(element.Texts.Count == element.Inputs.Count + element.Outputs.Count + 2);
		int num = 0;
		int num2 = 0;
		int num3 = 0;
		for (int i = 0; i < element.Inputs.Count; i++)
		{
			ICFCItem obj = element.Texts[i];
			ICFCText val = (ICFCText)(object)((obj is ICFCText) ? obj : null);
			GfxCell gfxCell = ((val != null) ? _adapter.GetCellForItem(((ICFCItem)val).Id) : null);
			Debug.Assert(gfxCell != null);
			gfxCell.Size = new Size(gfxCell.GetPreferredSize(_measurementGraphics).Width, _adapter.GridSize);
			num = Math.Max(num, gfxCell.Size.Width);
		}
		for (int j = element.Inputs.Count; j < element.Inputs.Count + element.Outputs.Count; j++)
		{
			ICFCItem obj2 = element.Texts[j];
			ICFCText val2 = (ICFCText)(object)((obj2 is ICFCText) ? obj2 : null);
			GfxCell gfxCell2 = ((val2 != null) ? _adapter.GetCellForItem(((ICFCItem)val2).Id) : null);
			Debug.Assert(gfxCell2 != null);
			gfxCell2.Size = new Size(gfxCell2.GetPreferredSize(_measurementGraphics).Width, _adapter.GridSize);
			num2 = Math.Max(num2, gfxCell2.Size.Width);
		}
		for (int k = element.Inputs.Count + element.Outputs.Count; k <= element.Inputs.Count + element.Outputs.Count + 1; k++)
		{
			ICFCItem obj3 = element.Texts[k];
			ICFCText val3 = (ICFCText)(object)((obj3 is ICFCText) ? obj3 : null);
			GfxCell gfxCell3 = ((val3 != null) ? _adapter.GetCellForItem(((ICFCItem)val3).Id) : null);
			Debug.Assert(gfxCell3 != null);
			Size preferredSize = gfxCell3.GetPreferredSize(_measurementGraphics);
			if (preferredSize.Width < 16)
			{
				preferredSize.Width = 16;
			}
			gfxCell3.Size = new Size(preferredSize.Width, _adapter.GridSize);
			num3 = Math.Max(num3, gfxCell3.Size.Width);
		}
		GfxCell cellForItem = _adapter.GetCellForItem(((ICFCItem)element).Id);
		Debug.Assert(cellForItem != null);
		int val4 = 0;
		if (cellForItem is CFCBoxElementCell && ((CFCBoxElementCell)cellForItem).ParametersButtonBounds != Rectangle.Empty)
		{
			val4 = ((CFCBoxElementCell)cellForItem).ParametersButtonBounds.Width;
		}
		int num4 = Math.Max(val4, Math.Max(num + num2 + _adapter.GridSize, num3)) / _adapter.GridSize + 3;
		int num5 = 0;
		int num6 = 0;
		int num7 = 0;
		if (_adapter.ShowBoxIcon && cellForItem != null && cellForItem is CFCBoxElementCell && ((CFCBoxElementCell)cellForItem).Image != null)
		{
			if (element is ICFCElement5 && ((ICFCElement5)element).ContainsExtensibleInputs && (from p in ((IEnumerable)element.Inputs).OfType<ICFCExtensiblePin>()
				where p.IsExtensiblePin
				select p).Count() == element.Inputs.Count)
			{
				num4 += 2;
			}
			num7 = _adapter.GridSize * 2;
			num5 = num4 * _adapter.GridSize / 2 - num7 / 2;
			num6 = num5 + num7;
			if (num > num5)
			{
				num4 += (num - num5) / _adapter.GridSize * 2 + 2;
				num5 = num4 * _adapter.GridSize / 2 - num7 / 2;
				num6 = num5 + num7;
			}
			if (num6 > num4 * _adapter.GridSize - num2)
			{
				num4 += (num6 - (num4 * _adapter.GridSize - num2)) / _adapter.GridSize * 2 + 2;
				num5 = num4 * _adapter.GridSize / 2 - num7 / 2;
				num6 = num5 + num7;
			}
		}
		for (int l = 0; l < element.Inputs.Count; l++)
		{
			ICFCItem obj4 = element.Inputs[l];
			ICFCPin val5 = (ICFCPin)(object)((obj4 is ICFCPin) ? obj4 : null);
			ICFCItem obj5 = element.Texts[l];
			ICFCText val6 = (ICFCText)(object)((obj5 is ICFCText) ? obj5 : null);
			GfxCell gfxCell4 = ((val5 != null) ? _adapter.GetCellForItem(((ICFCItem)val5).Id) : null);
			GfxCell obj6 = ((val6 != null) ? _adapter.GetCellForItem(((ICFCItem)val6).Id) : null);
			Debug.Assert(gfxCell4 != null);
			Debug.Assert(obj6 != null);
			gfxCell4.Bounds = _adapter.GridToPixel(new Rectangle(-1, l + 2, 1, 1));
			obj6.Location = _adapter.GridToPixel(new Point(0, l + 2));
		}
		for (int m = 0; m < element.Outputs.Count; m++)
		{
			ICFCItem obj7 = element.Outputs[m];
			ICFCPin val7 = (ICFCPin)(object)((obj7 is ICFCPin) ? obj7 : null);
			ICFCItem obj8 = element.Texts[element.Inputs.Count + m];
			ICFCText val8 = (ICFCText)(object)((obj8 is ICFCText) ? obj8 : null);
			GfxCell obj9 = ((val7 != null) ? _adapter.GetCellForItem(((ICFCItem)val7).Id) : null);
			GfxCell gfxCell5 = ((val8 != null) ? _adapter.GetCellForItem(((ICFCItem)val8).Id) : null);
			Debug.Assert(obj9 != null);
			Debug.Assert(gfxCell5 != null);
			obj9.Bounds = _adapter.GridToPixel(new Rectangle(num4, m + 2, 1, 1));
			gfxCell5.Location = new Point(num4 * _adapter.GridSize - gfxCell5.Width, (m + 2) * _adapter.GridSize);
		}
		for (int n = 0; n < 2; n++)
		{
			ICFCItem obj10 = element.Texts[element.Inputs.Count + element.Outputs.Count + n];
			ICFCText val9 = (ICFCText)(object)((obj10 is ICFCText) ? obj10 : null);
			GfxCell gfxCell6 = ((val9 != null) ? _adapter.GetCellForItem(((ICFCItem)val9).Id) : null);
			Debug.Assert(gfxCell6 != null);
			gfxCell6.Location = new Point((num4 * _adapter.GridSize - gfxCell6.Width) / 2, (1 - n) * _adapter.GridSize);
		}
		if (_adapter.ShowBoxIcon && cellForItem != null && cellForItem is CFCBoxElementCell && ((CFCBoxElementCell)cellForItem).Image != null)
		{
			GfxCell cellForItem2 = _adapter.GetCellForItem(element.Texts[element.Inputs.Count + element.Outputs.Count].Id);
			if (cellForItem2 != null)
			{
				Point location = new Point(num5, cellForItem2.Bottom + 1);
				Size size = new Size(num6 - num5, num7);
				if (num7 < size.Height && num7 < size.Width)
				{
					((CFCBoxElementCell)cellForItem).ImageLocation = new Rectangle(new Point(num4 * _adapter.GridSize / 2 - num7 / 2, location.Y), new Size(num7, num7));
				}
				else
				{
					((CFCBoxElementCell)cellForItem).ImageLocation = new Rectangle(location, size);
				}
			}
		}
		int num8 = 2;
		if (num7 / _adapter.GridSize == Math.Max(element.Inputs.Count, element.Outputs.Count))
		{
			num8++;
		}
		if (element.Parameters != null && element.Parameters.Count > 0)
		{
			num8++;
		}
		cellForItem.Size = _adapter.GridToPixel(new Size(num4, Math.Max(num7 / _adapter.GridSize, Math.Max(element.Inputs.Count, element.Outputs.Count)) + num8));
	}

	private void LayoutComposerSelectorElement(ICFCElement element)
	{
		Debug.Assert(element != null);
		Debug.Assert(element.Texts.Count == element.Inputs.Count + element.Outputs.Count);
		int num = 0;
		int num2 = 0;
		for (int i = 0; i < element.Inputs.Count; i++)
		{
			ICFCItem obj = element.Texts[i];
			ICFCText val = (ICFCText)(object)((obj is ICFCText) ? obj : null);
			GfxCell gfxCell = ((val != null) ? _adapter.GetCellForItem(((ICFCItem)val).Id) : null);
			Debug.Assert(gfxCell != null);
			gfxCell.Size = new Size(gfxCell.GetPreferredSize(_measurementGraphics).Width, _adapter.GridSize);
			num = Math.Max(num, gfxCell.Size.Width);
		}
		for (int j = element.Inputs.Count; j < element.Inputs.Count + element.Outputs.Count; j++)
		{
			ICFCItem obj2 = element.Texts[j];
			ICFCText val2 = (ICFCText)(object)((obj2 is ICFCText) ? obj2 : null);
			GfxCell gfxCell2 = ((val2 != null) ? _adapter.GetCellForItem(((ICFCItem)val2).Id) : null);
			Debug.Assert(gfxCell2 != null);
			gfxCell2.Size = new Size(gfxCell2.GetPreferredSize(_measurementGraphics).Width, _adapter.GridSize);
			num2 = Math.Max(num2, gfxCell2.Size.Width);
		}
		int num3 = (num + num2 + _adapter.GridSize) / _adapter.GridSize + 3;
		for (int k = 0; k < element.Inputs.Count; k++)
		{
			ICFCItem obj3 = element.Inputs[k];
			ICFCPin val3 = (ICFCPin)(object)((obj3 is ICFCPin) ? obj3 : null);
			ICFCItem obj4 = element.Texts[k];
			ICFCText val4 = (ICFCText)(object)((obj4 is ICFCText) ? obj4 : null);
			GfxCell gfxCell3 = ((val3 != null) ? _adapter.GetCellForItem(((ICFCItem)val3).Id) : null);
			GfxCell obj5 = ((val4 != null) ? _adapter.GetCellForItem(((ICFCItem)val4).Id) : null);
			Debug.Assert(gfxCell3 != null);
			Debug.Assert(obj5 != null);
			gfxCell3.Bounds = _adapter.GridToPixel(new Rectangle(-1, k, 1, 1));
			obj5.Location = _adapter.GridToPixel(new Point(0, k));
		}
		for (int l = 0; l < element.Outputs.Count; l++)
		{
			ICFCItem obj6 = element.Outputs[l];
			ICFCPin val5 = (ICFCPin)(object)((obj6 is ICFCPin) ? obj6 : null);
			ICFCItem obj7 = element.Texts[element.Inputs.Count + l];
			ICFCText val6 = (ICFCText)(object)((obj7 is ICFCText) ? obj7 : null);
			GfxCell obj8 = ((val5 != null) ? _adapter.GetCellForItem(((ICFCItem)val5).Id) : null);
			GfxCell gfxCell4 = ((val6 != null) ? _adapter.GetCellForItem(((ICFCItem)val6).Id) : null);
			Debug.Assert(obj8 != null);
			Debug.Assert(gfxCell4 != null);
			obj8.Bounds = _adapter.GridToPixel(new Rectangle(num3, l, 1, 1));
			gfxCell4.Location = new Point((num3 - 1) * _adapter.GridSize - gfxCell4.Width, l * _adapter.GridSize);
		}
		GfxCell cellForItem = _adapter.GetCellForItem(((ICFCItem)element).Id);
		Debug.Assert(cellForItem != null);
		cellForItem.Size = _adapter.GridToPixel(new Size(num3, Math.Max(element.Inputs.Count, element.Outputs.Count)));
	}

	private void LayoutSimpleElement(ICFCElement element)
	{
		//IL_0095: Unknown result type (might be due to invalid IL or missing references)
		//IL_009a: Unknown result type (might be due to invalid IL or missing references)
		//IL_009f: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a0: Unknown result type (might be due to invalid IL or missing references)
		//IL_00ba: Expected I4, but got Unknown
		//IL_00ce: Unknown result type (might be due to invalid IL or missing references)
		//IL_00d9: Expected O, but got Unknown
		//IL_010c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0117: Expected O, but got Unknown
		Debug.Assert(element != null);
		Debug.Assert(element.Texts != null);
		if (element.Texts.Count != 1)
		{
			return;
		}
		ICFCItem obj = element.Texts[0];
		ICFCText val = (ICFCText)(object)((obj is ICFCText) ? obj : null);
		GfxCell cellForItem = _adapter.GetCellForItem(((ICFCItem)element).Id);
		GfxCell gfxCell = ((val != null) ? _adapter.GetCellForItem(((ICFCItem)val).Id) : null);
		Debug.Assert(cellForItem != null);
		Debug.Assert(gfxCell != null);
		if (cellForItem.Size == Size.Empty)
		{
			if (element is ICFCElement2)
			{
				PageArea pageArea = ((ICFCElement2)element).PageArea;
				switch ((int)pageArea)
				{
				default:
					AdaptSize(cellForItem, gfxCell);
					break;
				case 3:
					if (_adapter.GetMarginRect((ICFCElement2)element, (PageArea)1).IntersectsWith(cellForItem.AbsoluteBounds))
					{
						AdaptSize(element, cellForItem, gfxCell);
					}
					else
					{
						AdaptSize(cellForItem, gfxCell);
					}
					break;
				case 4:
					if (_adapter.GetMarginRect((ICFCElement2)element, (PageArea)2).IntersectsWith(cellForItem.AbsoluteBounds))
					{
						AdaptSize(element, cellForItem, gfxCell);
					}
					else
					{
						AdaptSize(cellForItem, gfxCell);
					}
					break;
				case 1:
				case 2:
					if (((ICFCElement2)((element is ICFCElement2) ? element : null)).OwningPageId != -1 && _adapter.Host.SelectedPageIds != null)
					{
						AdaptSize(element, cellForItem, gfxCell);
					}
					else
					{
						AdaptSize(cellForItem, gfxCell);
					}
					break;
				}
			}
			else
			{
				Size preferredSize = gfxCell.GetPreferredSize(_measurementGraphics);
				gfxCell.Size = new Size((preferredSize.Width / _adapter.GridSize + 1) * _adapter.GridSize, (preferredSize.Height / _adapter.GridSize + 1) * _adapter.GridSize);
				cellForItem.Size = new Size(gfxCell.Size.Width + 2 * _adapter.GridSize, gfxCell.Size.Height);
			}
		}
		else
		{
			gfxCell.Size = new Size(cellForItem.Width - 2 * _adapter.GridSize, cellForItem.Size.Height);
		}
		gfxCell.Location = _adapter.GridToPixel(new Point(1, 0));
		if (element.Inputs != null && element.Inputs.Count == 1)
		{
			GfxCell cellForItem2 = _adapter.GetCellForItem(element.Inputs[0].Id);
			Debug.Assert(cellForItem2 != null);
			cellForItem2.Bounds = _adapter.GridToPixel(new Rectangle(-1, 0, 1, 1));
		}
		if (element.Outputs != null && element.Outputs.Count == 1)
		{
			GfxCell cellForItem3 = _adapter.GetCellForItem(element.Outputs[0].Id);
			Debug.Assert(cellForItem3 != null);
			cellForItem3.Bounds = new Rectangle(new Point(cellForItem.Width, 0), _adapter.GridToPixel(new Size(1, 1)));
		}
	}

	private void AdaptSize(GfxCell elementCell, GfxCell textCell)
	{
		Size preferredSize = textCell.GetPreferredSize(_measurementGraphics);
		textCell.Size = new Size((preferredSize.Width / _adapter.GridSize + 1) * _adapter.GridSize, (preferredSize.Height / _adapter.GridSize + 1) * _adapter.GridSize);
		elementCell.Size = new Size(textCell.Size.Width + 2 * _adapter.GridSize, textCell.Size.Height);
	}

	private void AdaptSize(ICFCElement element, GfxCell elementCell, GfxCell textCell)
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		ICFCPage owningPage = ((ICFCElement2)element).OwningPage;
		Debug.Assert(owningPage != null);
		int num = owningPage.MarginWidth;
		if (num <= 0)
		{
			num = OptionsHelper.DefaultMarginWidth;
		}
		elementCell.Size = new Size((num - 2) * _adapter.GridSize, _adapter.GridSize);
		textCell.Size = new Size(elementCell.Width - 2 * _adapter.GridSize, elementCell.Height);
	}
}
