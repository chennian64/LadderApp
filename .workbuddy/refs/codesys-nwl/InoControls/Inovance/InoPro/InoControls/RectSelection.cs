using System;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls;

public class RectSelection : Selection
{
	private struct TextAndWidth
	{
		public string Text;

		public int Width;
	}

	private int _nExtraStartVirt;

	private int _nExtraEndVirt;

	private bool _bEditStarted;

	public int ExtraStartVirt
	{
		get
		{
			return _nExtraStartVirt;
		}
		set
		{
			_nExtraStartVirt = value;
		}
	}

	public int ExtraEndVirt
	{
		get
		{
			return _nExtraEndVirt;
		}
		set
		{
			_nExtraEndVirt = value;
		}
	}

	public bool EditStarted
	{
		get
		{
			return _bEditStarted;
		}
		set
		{
			_bEditStarted = value;
		}
	}

	public RectSelection()
	{
	}

	public RectSelection(Selection s)
		: base(s)
	{
	}

	public RectSelection(int nStart, int nEnd)
		: base(nStart, nEnd)
	{
	}

	public RectSelection(int nStartLine, int nStart, int nEndLine, int nEnd)
	{
		base.StartLine = nStartLine;
		base.Start = nStart;
		base.EndLine = nEndLine;
		base.End = nEnd;
	}

	public RectSelection(Buffer buffer, int nStartLine, int nStartColumn, int nEndLine, int nEndColumn)
	{
		base.StartLine = nStartLine;
		base.EndLine = nEndLine;
		base.Start = buffer.FindOffsetByVirtualColumn(nStartLine, nStartColumn, out var nTotalVirtualWidth);
		if (base.Start == -1)
		{
			_nExtraStartVirt = nStartColumn - nTotalVirtualWidth;
			base.Start = buffer.GetLineEndOffset(nStartLine) - 1;
		}
		else
		{
			base.Start += buffer.GetLineStartOffset(nStartLine);
		}
		base.End = buffer.FindOffsetByVirtualColumn(nEndLine, nEndColumn, out nTotalVirtualWidth);
		if (base.End == -1)
		{
			_nExtraEndVirt = nEndColumn - nTotalVirtualWidth;
			base.End = buffer.GetLineEndOffset(nEndLine) - 1;
		}
		else
		{
			base.End += buffer.GetLineStartOffset(nEndLine);
		}
	}

	public int GetStartColumn(Buffer buffer)
	{
		int val = buffer.GetVirtualWidth(base.StartLine, base.Start - buffer.GetLineStartOffset(base.StartLine)) + _nExtraStartVirt;
		int val2 = buffer.GetVirtualWidth(base.EndLine, base.End - buffer.GetLineStartOffset(base.EndLine)) + _nExtraEndVirt;
		return Math.Min(val, val2);
	}

	public int GetEndColumn(Buffer buffer)
	{
		int val = buffer.GetVirtualWidth(base.StartLine, base.Start - buffer.GetLineStartOffset(base.StartLine)) + _nExtraStartVirt;
		int val2 = buffer.GetVirtualWidth(base.EndLine, base.End - buffer.GetLineStartOffset(base.EndLine)) + _nExtraEndVirt;
		return Math.Max(val, val2);
	}

	public override int GetStart(Buffer buffer, int nLine)
	{
		return GetColumnOnOtherLine(buffer, base.StartLine, nLine, GetStartColumn(buffer));
	}

	public override int GetEnd(Buffer buffer, int nLine)
	{
		return GetColumnOnOtherLine(buffer, base.StartLine, nLine, GetEndColumn(buffer));
	}

	public override void GetText(Buffer buffer, LStringBuilder builder)
	{
		int startColumn = GetStartColumn(buffer);
		int endColumn = GetEndColumn(buffer);
		for (int i = base.StartLine; i <= base.EndLine; i++)
		{
			int lineStartOffset = buffer.GetLineStartOffset(i);
			int lineLength = buffer.GetLineLength(i);
			int nTotalVirtualWidth;
			int num = buffer.FindOffsetByVirtualColumn(i, startColumn, out nTotalVirtualWidth);
			int num2 = buffer.FindOffsetByVirtualColumn(i, endColumn, out nTotalVirtualWidth);
			if (num == -1)
			{
				num = lineLength;
			}
			if (num2 == -1)
			{
				num2 = lineLength;
			}
			builder.Append(buffer.GetText(lineStartOffset + num, num2 - num));
			if (i != base.EndLine)
			{
				builder.Append('\n');
			}
		}
		builder.Append("\0BLOCKSELECTION");
	}

	public override int SetText(Buffer buffer, string stText)
	{
		int startColumn = GetStartColumn(buffer);
		int endColumn = GetEndColumn(buffer);
		int num = 0;
		int num2 = 0;
		LList<TextAndWidth> lList = new LList<TextAndWidth>();
		if (stText != null)
		{
			int num3 = 0;
			int num4 = startColumn;
			int tabSize = buffer.Properties.TabSize;
			for (int i = 0; i < stText.Length; i++)
			{
				switch (stText[i])
				{
				case '\n':
				{
					TextAndWidth item = default(TextAndWidth);
					num2++;
					item.Text = stText.Substring(num3, i);
					num3 = i + 1;
					num = Math.Max(num, num4);
					item.Width = num4;
					num4 = startColumn;
					lList.Add(item);
					break;
				}
				case '\t':
					num4 += tabSize - num4 % tabSize;
					break;
				default:
					num4++;
					break;
				}
			}
			if (num3 != stText.Length)
			{
				num2++;
				TextAndWidth item2 = default(TextAndWidth);
				item2.Text = stText.Substring(num3);
				item2.Width = num4;
				lList.Add(item2);
				num = Math.Max(num, num4);
			}
		}
		int result = 0;
		int num5 = Math.Max(base.StartLine + num2 - 1, base.EndLine);
		int nTotalVirtualWidth;
		for (int j = base.StartLine; j <= num5; j++)
		{
			if (j == buffer.LineCount)
			{
				buffer.Insert(buffer.Length, "\n");
			}
			int lineStartOffset = buffer.GetLineStartOffset(j);
			int lineLength = buffer.GetLineLength(j);
			int num6 = buffer.FindOffsetByVirtualColumn(j, startColumn, out nTotalVirtualWidth);
			int num7 = 0;
			if (num6 == -1)
			{
				num7 = startColumn - nTotalVirtualWidth;
				num6 = lineLength;
			}
			int num8 = buffer.FindOffsetByVirtualColumn(j, endColumn, out nTotalVirtualWidth);
			if (num8 == -1)
			{
				num8 = lineLength;
			}
			buffer.Remove(num6 + lineStartOffset, num8 - num6);
			int index = j - base.StartLine;
			int num9 = ((num8 != lineLength) ? ((j - base.StartLine < num2) ? (num - lList[index].Width) : ((num2 != 1) ? (num - startColumn) : (num - lList[0].Width))) : 0);
			string empty = string.Empty;
			empty = ((num2 == 1) ? lList[0].Text : ((j - base.StartLine >= num2) ? string.Empty : lList[index].Text));
			if (num7 != 0)
			{
				buffer.Insert(num6 + lineStartOffset, TextUtilities.CreateWhitespace(num7, 0));
			}
			buffer.Insert(num6 + lineStartOffset + num7, empty);
			if (num9 > 0)
			{
				buffer.Insert(num6 + lineStartOffset + num7 + empty.Length, TextUtilities.CreateWhitespace(num9, 0));
			}
			result = num6 + lineStartOffset + num7 + num9 + empty.Length;
		}
		if (stText == null || stText.Length == 0)
		{
			return Math.Min(base.End, buffer.Length);
		}
		if (num2 == 1)
		{
			return result;
		}
		if (num5 != buffer.LineCount - 1)
		{
			int num10 = buffer.FindOffsetByVirtualColumn(num5 + 1, startColumn, out nTotalVirtualWidth);
			if (num10 == -1)
			{
				buffer.InsertAtColumn(num5 + 1, startColumn, string.Empty);
				return buffer.GetLineEndOffset(num5 + 1) - 1;
			}
			return buffer.GetLineStartOffset(num5 + 1) + num10;
		}
		return result;
	}

	public override object Clone()
	{
		return new RectSelection
		{
			Start = base.Start,
			End = base.End,
			StartLine = base.StartLine,
			EndLine = base.EndLine,
			ExtraStartVirt = ExtraStartVirt,
			ExtraEndVirt = ExtraEndVirt
		};
	}

	private int GetColumnOnOtherLine(Buffer buffer, int nLine1, int nLine2, int nColumn)
	{
		int nTotalVirtualWidth;
		int num = buffer.FindOffsetByVirtualColumn(nLine2, nColumn, out nTotalVirtualWidth);
		if (num == -1)
		{
			return buffer.GetLineEndOffset(nLine2) - 1;
		}
		return buffer.GetLineStartOffset(nLine2) + num;
	}

	public override RectSelection CreateRectSelectionByMovingLeft(Buffer buffer, int caret, out bool moveCaret)
	{
		moveCaret = true;
		int startColumn = GetStartColumn(buffer);
		int endColumn = GetEndColumn(buffer);
		int num = buffer.FindLineByOffset(caret);
		int num2 = caret - buffer.GetLineStartOffset(num);
		int virtualColumn = buffer.GetVirtualColumn(num, num2);
		int num3 = -1;
		if (caret > 0 && num2 != virtualColumn)
		{
			num3 = GetAlternativeSelection(buffer, caret - 1, num, num2 - 1);
		}
		if (num != base.StartLine)
		{
			int nTotalVirtualWidth;
			int num4 = buffer.FindOffsetByVirtualColumn(base.StartLine, startColumn, out nTotalVirtualWidth);
			int alternativeSelection = GetAlternativeSelection(buffer, base.Start - 1, base.StartLine, num4 - 1);
			num3 = ((num3 <= 0) ? alternativeSelection : Math.Min(num3, alternativeSelection));
			if (num3 == -1)
			{
				num3 = GetAlternativeSelection(buffer, base.Start, base.StartLine, num4);
			}
		}
		if (virtualColumn == startColumn)
		{
			if ((startColumn > 0 && num3 < 0) || num3 == startColumn)
			{
				return new RectSelection(buffer, base.StartLine, startColumn - 1, base.EndLine, endColumn);
			}
			return new RectSelection(buffer, base.StartLine, num3, base.EndLine, endColumn);
		}
		if (num2 >= buffer.GetLineLength(num) && endColumn > virtualColumn)
		{
			moveCaret = false;
		}
		if ((virtualColumn > startColumn && virtualColumn < endColumn) & moveCaret)
		{
			return new RectSelection(buffer, base.StartLine, startColumn, base.EndLine, endColumn);
		}
		if (virtualColumn > endColumn && startColumn < endColumn)
		{
			return new RectSelection(buffer, base.StartLine, startColumn, base.EndLine, endColumn);
		}
		if (num3 > 0 && buffer.IsAtIntermediatePosition(num3, endColumn))
		{
			if (virtualColumn == endColumn && endColumn > startColumn)
			{
				return new RectSelection(buffer, base.StartLine, startColumn, base.EndLine, num3);
			}
			moveCaret = true;
			return null;
		}
		if (endColumn > startColumn)
		{
			return new RectSelection(buffer, base.StartLine, startColumn, base.EndLine, endColumn - 1);
		}
		return null;
	}

	private int GetAlternativeSelection(Buffer buffer, int caret, int caretLine, int caretColumn)
	{
		if (caret < 0 || caretLine < 0 || caretColumn < 0)
		{
			return -1;
		}
		if (buffer.GetText(caret, 1) == "\t")
		{
			return buffer.GetVirtualColumn(caretLine, caretColumn);
		}
		return -1;
	}

	public override RectSelection CreateRectSelectionByMovingRight(Buffer buffer, int caret, out bool moveCaret)
	{
		moveCaret = true;
		int startColumn = GetStartColumn(buffer);
		int endColumn = GetEndColumn(buffer);
		int num = buffer.FindLineByOffset(caret);
		int num2 = caret - buffer.GetLineStartOffset(num);
		int virtualColumn = buffer.GetVirtualColumn(num, num2);
		int num3 = -1;
		if (caret > 0 && num2 != virtualColumn)
		{
			num3 = GetAlternativeSelection(buffer, caret - 1, num, num2 - 1);
		}
		if (num != base.EndLine)
		{
			int nTotalVirtualWidth;
			int num4 = buffer.FindOffsetByVirtualColumn(base.EndLine, endColumn, out nTotalVirtualWidth);
			int alternativeSelection = GetAlternativeSelection(buffer, base.End - 1, base.EndLine, num4 - 1);
			num3 = ((num3 <= 0) ? alternativeSelection : Math.Max(num3, alternativeSelection));
		}
		if (virtualColumn == startColumn && startColumn != endColumn)
		{
			if (num2 < buffer.GetLineLength(num))
			{
				return new RectSelection(buffer, base.StartLine, startColumn + 1, base.EndLine, endColumn);
			}
			moveCaret = false;
		}
		else
		{
			if (virtualColumn >= startColumn || startColumn >= endColumn)
			{
				if (num2 >= buffer.GetLineLength(num) || endColumn < virtualColumn)
				{
					moveCaret = false;
				}
				if (num3 > 0 && num3 < startColumn && buffer.IsAtIntermediatePosition(num3, startColumn))
				{
					return new RectSelection(buffer, base.StartLine, num3, base.EndLine, endColumn + 1);
				}
				if ((virtualColumn > startColumn && virtualColumn < endColumn) & moveCaret)
				{
					return new RectSelection(buffer, base.StartLine, startColumn, base.EndLine, endColumn);
				}
				return new RectSelection(buffer, base.StartLine, startColumn, base.EndLine, endColumn + 1);
			}
			if (num2 < buffer.GetLineLength(num))
			{
				return new RectSelection(buffer, base.StartLine, startColumn, base.EndLine, endColumn);
			}
			moveCaret = false;
		}
		return null;
	}

	public override RectSelection CreateRectSelectionByMovingUp(Buffer buffer, int caret, out bool moveCaret)
	{
		moveCaret = true;
		int startColumn = GetStartColumn(buffer);
		int endColumn = GetEndColumn(buffer);
		int num = buffer.FindLineByOffset(caret);
		if (num == base.StartLine)
		{
			if (base.StartLine > 0)
			{
				return new RectSelection(buffer, base.StartLine - 1, startColumn, base.EndLine, endColumn);
			}
		}
		else if (base.EndLine > base.StartLine)
		{
			if (num != base.EndLine)
			{
				moveCaret = false;
			}
			return new RectSelection(buffer, base.StartLine, startColumn, base.EndLine - 1, endColumn);
		}
		return null;
	}

	public override RectSelection CreateRectSelectionByMovingDown(Buffer buffer, int caret, out bool moveCaret)
	{
		moveCaret = true;
		int startColumn = GetStartColumn(buffer);
		int endColumn = GetEndColumn(buffer);
		int num = buffer.FindLineByOffset(caret);
		if (num == base.EndLine)
		{
			if (base.EndLine < buffer.LineCount - 1)
			{
				if (buffer.GetLineStartOffset(base.EndLine + 1) + endColumn >= buffer.Length && base.EndLine + 1 == buffer.LineCount - 1)
				{
					moveCaret = false;
				}
				return new RectSelection(buffer, base.StartLine, startColumn, base.EndLine + 1, endColumn);
			}
		}
		else if (num == base.StartLine && base.StartLine < base.EndLine)
		{
			return new RectSelection(buffer, base.StartLine + 1, startColumn, base.EndLine, endColumn);
		}
		return null;
	}
}
