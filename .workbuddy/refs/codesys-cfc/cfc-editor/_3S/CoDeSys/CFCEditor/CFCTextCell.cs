using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Drawing;
using System.Linq;
using System.Runtime.CompilerServices;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.CFCEditor;

internal abstract class CFCTextCell : CFCCell, ICFCTextCell, ICFCCell, IGfxCell
{
	protected Rectangle _measuredDisplayStringRect = Rectangle.Empty;

	public abstract StringFormat StringFormat { get; }

	public abstract int SelectionStart { get; }

	public abstract int SelectionLength { get; }

	public event CancelEventHandler BeforeEdit;

	public event AfterEditCancelEventHandler AfterEdit;

	public event EditDoneEventHandler EditDone;

	protected CFCTextCell(GfxEdAdapter adapter, long nItemId)
		: base(adapter, nItemId)
	{
	}

	public abstract bool BeginEdit(int nSelectionStart, int nSelectionLength);

	public abstract bool BeginEdit(char cInitial);

	public abstract bool EndEdit(bool bCancel, bool bByKeyboard);

	public abstract void DoEdit(string stNewText);

	protected virtual void OnBeforeEdit(CancelEventArgs e)
	{
		if (this.BeforeEdit != null)
		{
			this.BeforeEdit(this, e);
		}
	}

	protected virtual void OnAfterEdit(AfterEditCancelEventArgs e)
	{
		if (this.AfterEdit != null)
		{
			this.AfterEdit(this, e);
		}
	}

	protected virtual void OnEditDone(EventArgs e)
	{
		if (this.EditDone != null)
		{
			this.EditDone(this, e);
		}
	}

	protected override void OnDoubleClick(EventArgs e)
	{
		base.OnDoubleClick(e);
		GfxCell parent = base.Parent;
		if (parent != null && parent is CFCInputElementCell)
		{
			((CFCInputElementCell)parent).PrepareValue();
		}
	}

	internal void DrawMessageIndication(Graphics g, IEnumerable<MessageIndication> messages)
	{
		MessageIndication messageIndication = messages.FirstOrDefault((MessageIndication p) => p.Precompile && ((int)p.Severity == 2 || (int)p.Severity == 1));
		MessageIndication messageIndication2 = messages.FirstOrDefault((MessageIndication p) => !p.Precompile && ((int)p.Severity == 2 || (int)p.Severity == 1));
		MessageIndication messageIndication3 = messages.FirstOrDefault((MessageIndication p) => p.Precompile && (int)p.Severity == 4);
		MessageIndication messageIndication4 = messages.FirstOrDefault((MessageIndication p) => !p.Precompile && (int)p.Severity == 4);
		Rectangle measuredDisplayStringRect = GetMeasuredDisplayStringRect(g);
		if (messageIndication != null)
		{
			Common.DrawWavyMessageIndication(g, Pens.Red, measuredDisplayStringRect);
		}
		else if (messageIndication2 != null)
		{
			Common.DrawLineMessageIndication(g, Pens.Red, measuredDisplayStringRect);
		}
		else if (messageIndication3 != null)
		{
			Common.DrawWavyMessageIndication(g, Pens.Blue, measuredDisplayStringRect);
		}
		else if (messageIndication4 != null)
		{
			Common.DrawLineMessageIndication(g, Pens.Blue, measuredDisplayStringRect);
		}
	}

	protected Rectangle GetMeasuredDisplayStringRect(Graphics g)
	{
		if (!_measuredDisplayStringRect.IsEmpty)
		{
			return _measuredDisplayStringRect;
		}
		Rectangle measuredDisplayStringRect = Rectangle.Empty;
		StringFormat stringFormat = StringFormat.Clone() as StringFormat;
		stringFormat.Alignment = StringAlignment.Near;
		IEnumerable<string> enumerable = Common.ChunkUpTo(base.Text, 32);
		int num = 0;
		int num2 = 0;
		foreach (string item in enumerable)
		{
			List<CharacterRange> list = new List<CharacterRange>();
			for (int i = 0; i < item.Length; i++)
			{
				_ = num * 32 + i;
				_ = 0;
				list.Add(new CharacterRange(i, 1));
			}
			stringFormat.SetMeasurableCharacterRanges(list.ToArray());
			Region[] array = g.MeasureCharacterRanges(item, base.Font, base.AbsoluteBounds, stringFormat);
			for (int j = 0; j < array.Count(); j++)
			{
				Rectangle rectangle = Rectangle.Round(array[j].GetBounds(g));
				if (measuredDisplayStringRect.IsEmpty)
				{
					measuredDisplayStringRect = rectangle;
					continue;
				}
				measuredDisplayStringRect.Width += rectangle.Width;
				num2 = rectangle.Width;
			}
			num++;
		}
		if (num > 3)
		{
			measuredDisplayStringRect.Width += 3 * num2;
		}
		if (measuredDisplayStringRect.IsEmpty)
		{
			_measuredDisplayStringRect = base.AbsoluteBounds;
		}
		else
		{
			_measuredDisplayStringRect = measuredDisplayStringRect;
		}
		return _measuredDisplayStringRect;
	}

	[SpecialName]
	Rectangle IGfxCell.get_Bounds()
	{
		return base.Bounds;
	}

	[SpecialName]
	string IGfxCell.get_Text()
	{
		return base.Text;
	}

	[SpecialName]
	bool IGfxCell.get_Enabled()
	{
		return base.Enabled;
	}

	[SpecialName]
	bool IGfxCell.get_Visible()
	{
		return base.Visible;
	}

	void IGfxCell.Focus()
	{
		Focus();
	}
}
