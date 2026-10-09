using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Drawing;
using System.Linq;
using System.Text.RegularExpressions;

namespace _3S.CoDeSys.NWLEditor;

internal abstract class AbstractNWLTextCell : AbstractNWLBasicCell
{
	protected StringFormat _format;

	private bool _bEditable = true;

	protected StringAlignment _alignment = StringAlignment.Center;

	protected bool _bIgnoreStringFormat;

	public override bool UserCanResize => false;

	public override bool UserCanMove => false;

	public virtual bool Editable
	{
		get
		{
			return _bEditable;
		}
		set
		{
			_bEditable = value;
		}
	}

	protected virtual IList<long> AssociatedPositions => null;

	public StringAlignment Alignment
	{
		get
		{
			return _alignment;
		}
		set
		{
			_alignment = value;
		}
	}

	public event CancelEventHandler BeforeEdit;

	public event AfterEditCancelEventHandler AfterEdit;

	protected AbstractNWLTextCell()
	{
	}

	protected AbstractNWLTextCell(long nItemId)
		: base(nItemId)
	{
	}

	public abstract bool BeginEdit();

	public abstract void GetLineByPosition(long nPosition, out int nLine, out int nLineStartOffset);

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

	protected void InitFormat()
	{
		if (_format == null)
		{
			_format = new StringFormat(StringFormat.GenericDefault);
			_format.Alignment = _alignment;
			_format.LineAlignment = StringAlignment.Center;
			_format.Trimming = StringTrimming.EllipsisCharacter;
		}
	}

	protected void DrawMessageIndication(Graphics g)
	{
		if (!(base.Control.Parent is NWLEditor) || !(base.Tag is long))
		{
			return;
		}
		IEnumerable<MessageIndication> messageIndications = ((NWLEditor)base.Control.Parent).MessageIndicationController.GetMessageIndications((MessageIndication p) => p.ItemId == (long)base.Tag);
		if (!messageIndications.Any() && this is NWLSTSnippetCell)
		{
			IList<long> associatedPositions = Common.CellAffectedPositions(this as NWLSTSnippetCell);
			if (associatedPositions != null)
			{
				messageIndications = ((NWLEditor)base.Control.Parent).MessageIndicationController.GetMessageIndications((MessageIndication p) => associatedPositions.Contains(p.ItemId));
			}
		}
		if (messageIndications.Any())
		{
			IEnumerable<MessageIndication> enumerable = messageIndications.Where((MessageIndication p) => p.Precompile && ((int)p.Severity == 2 || (int)p.Severity == 1));
			IEnumerable<MessageIndication> enumerable2 = messageIndications.Where((MessageIndication p) => !p.Precompile && ((int)p.Severity == 2 || (int)p.Severity == 1));
			IEnumerable<MessageIndication> enumerable3 = messageIndications.Where((MessageIndication p) => p.Precompile && (int)p.Severity == 4);
			IEnumerable<MessageIndication> enumerable4 = messageIndications.Where((MessageIndication p) => !p.Precompile && (int)p.Severity == 4);
			if (enumerable.Any())
			{
				IndicateMessages(enumerable, g, bPrecompile: true, bError: true);
			}
			else if (enumerable2.Any())
			{
				IndicateMessages(enumerable2, g, bPrecompile: false, bError: true);
			}
			else if (enumerable3.Any())
			{
				IndicateMessages(enumerable3, g, bPrecompile: true, bError: false);
			}
			else if (enumerable4.Any())
			{
				IndicateMessages(enumerable4, g, bPrecompile: false, bError: false);
			}
		}
	}

	private void IndicateMessages(IEnumerable<MessageIndication> messages, Graphics g, bool bPrecompile, bool bError)
	{
		if (!messages.Any())
		{
			return;
		}
		foreach (MessageIndication message in messages)
		{
			GetLineByPosition(message.Message.Position, out var nLine, out var nLineStartOffset);
			Rectangle measuredDisplayStringRect = GetMeasuredDisplayStringRect(g, nLine, message.Message.PositionOffset, (message.Message.Length == 0) ? base.Text.Length : message.Message.Length);
			if (nLineStartOffset >= 0)
			{
				measuredDisplayStringRect.X += 3 * nLineStartOffset - message.Message.PositionOffset;
			}
			if (!measuredDisplayStringRect.IsEmpty)
			{
				if (bPrecompile && bError)
				{
					DrawWavyMessageIndication(g, Pens.Red, measuredDisplayStringRect);
				}
				else if (!bPrecompile && bError)
				{
					DrawLineMessageIndication(g, Pens.Red, measuredDisplayStringRect);
				}
				else if (bPrecompile && !bError)
				{
					DrawWavyMessageIndication(g, Pens.Blue, measuredDisplayStringRect);
				}
				else if (!bPrecompile && !bError)
				{
					DrawLineMessageIndication(g, Pens.Blue, measuredDisplayStringRect);
				}
			}
		}
	}

	private void DrawLineMessageIndication(Graphics g, Pen pen, Rectangle rect)
	{
		g.DrawLine(pen, rect.Left, rect.Bottom - 2, rect.Right, rect.Bottom - 2);
		g.DrawLine(pen, rect.Left, rect.Bottom, rect.Right, rect.Bottom);
	}

	private void DrawWavyMessageIndication(Graphics g, Pen pen, Rectangle rect)
	{
		int num = rect.Bottom - 2;
		for (int i = rect.Left; i < rect.Right; i += 4)
		{
			g.DrawLine(pen, i, num, i + 1, num - 1);
			g.DrawLine(pen, i + 1, num - 1, i + 3, num + 1);
		}
	}

	private Rectangle GetMeasuredDisplayStringRect(Graphics g, int nLine, short nOffset, int nLength)
	{
		Rectangle result = Rectangle.Empty;
		new List<Rectangle>();
		if (_format == null)
		{
			InitFormat();
		}
		StringFormat formats = _format.Clone() as StringFormat;
		string[] array = Regex.Split(base.Text, "\n");
		int num = -1;
		Rectangle absoluteBounds = base.AbsoluteBounds;
		int num2 = -1;
		if (array != null && array.Length != 0)
		{
			if (nLine >= array.Length)
			{
				return Rectangle.Empty;
			}
			string text = array[nLine];
			if (nOffset + nLength > text.Length)
			{
				return GetBoundingRect(text, formats, g);
			}
			string text2 = text.Substring(0, nOffset);
			string text3 = text.Substring(nOffset, nLength);
			if (text3.Equals("?", StringComparison.InvariantCultureIgnoreCase) && !(this is NWLSTSnippetCell))
			{
				text3 = base.Text;
			}
			if (nOffset == 0)
			{
				result = GetBoundingRect(text3, formats, g);
				if (result.IsEmpty)
				{
					result = base.AbsoluteBounds;
				}
				if (num < 0)
				{
					num = result.Height;
				}
				if (this is NWLSTSnippetCell)
				{
					if (num2 < 0)
					{
						num2 = result.Y - absoluteBounds.Y;
						result.Y -= num2 - 2;
					}
					if (nLine > 0)
					{
						result.Y += nLine * num - 2;
					}
				}
			}
			else
			{
				Rectangle boundingRect = GetBoundingRect(text2, formats, g);
				result = GetBoundingRect(text3, formats, g);
				if (result.IsEmpty)
				{
					result = base.AbsoluteBounds;
				}
				if (num < 0)
				{
					num = result.Height;
				}
				if (this is NWLSTSnippetCell)
				{
					if (num2 < 0)
					{
						num2 = result.Y - absoluteBounds.Y;
						result.Y -= num2 - 2;
					}
					if (nLine > 0)
					{
						result.Y += nLine * num - 2;
					}
				}
				result.X += boundingRect.Width + boundingRect.Width / text2.Length;
			}
		}
		return result;
	}

	private Rectangle GetBoundingRect(string stText, StringFormat formats, Graphics g)
	{
		Rectangle result = Rectangle.Empty;
		IEnumerable<string> enumerable = ChunkUpTo(stText, 32);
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
			formats.SetMeasurableCharacterRanges(list.ToArray());
			Region[] array = g.MeasureCharacterRanges(item, base.Font, base.AbsoluteBounds, formats);
			for (int j = 0; j < array.Length; j++)
			{
				Rectangle rectangle = Rectangle.Round(array[j].GetBounds(g));
				if (result.IsEmpty)
				{
					result = rectangle;
					continue;
				}
				result.Width += rectangle.Width;
				num2 = rectangle.Width;
			}
			num++;
		}
		if (num > 3)
		{
			result.Width += 3 * num2;
		}
		return result;
	}

	private IEnumerable<string> ChunkUpTo(string str, int maxChunkSize)
	{
		for (int i = 0; i < str.Length; i += maxChunkSize)
		{
			yield return str.Substring(i, Math.Min(maxChunkSize, str.Length - i));
		}
	}

	public Size GetPreferredSize(Graphics measurementGraphics, int nWidth = -1)
	{
		if (measurementGraphics == null)
		{
			throw new ArgumentNullException("measurementGraphics");
		}
		Size empty = Size.Empty;
		empty = ((nWidth < 0) ? measurementGraphics.MeasureString(base.Text, base.Font).ToSize() : measurementGraphics.MeasureString(base.Text, base.Font, nWidth).ToSize());
		empty.Width += 5;
		return empty;
	}
}
