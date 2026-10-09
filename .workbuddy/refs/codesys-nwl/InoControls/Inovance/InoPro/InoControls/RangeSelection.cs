using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls;

public class RangeSelection : Selection
{
	public RangeSelection()
	{
	}

	public RangeSelection(Selection s)
		: base(s)
	{
	}

	public RangeSelection(int nStart, int nEnd)
		: base(nStart, nEnd)
	{
	}

	public override int GetStart(Buffer buffer, int nLine)
	{
		if (nLine == base.StartLine)
		{
			return base.Start;
		}
		return buffer.GetLineStartOffset(nLine);
	}

	public override int GetEnd(Buffer buffer, int nLine)
	{
		if (nLine == base.EndLine)
		{
			return base.End;
		}
		return buffer.GetLineEndOffset(nLine) - 1;
	}

	public override void GetText(Buffer buffer, LStringBuilder builder)
	{
		builder.Append(buffer.GetText(base.Start, base.End - base.Start));
	}

	public override int SetText(Buffer buffer, string stText)
	{
		buffer.Remove(base.Start, base.End - base.Start);
		if (stText != null && stText.Length != 0)
		{
			int num = buffer.Insert(base.Start, stText);
			return base.Start + num;
		}
		return base.Start;
	}

	public override object Clone()
	{
		return new RangeSelection
		{
			Start = base.Start,
			End = base.End,
			StartLine = base.StartLine,
			EndLine = base.EndLine
		};
	}

	public override RectSelection CreateRectSelectionByMovingLeft(Buffer buffer, int caret, out bool moveCaret)
	{
		moveCaret = true;
		if (base.StartLine != base.EndLine)
		{
			return null;
		}
		if (caret == base.Start)
		{
			int nColumn = base.Start - buffer.GetLineStartOffset(base.StartLine) - 1;
			int nColumn2 = base.End - buffer.GetLineStartOffset(base.StartLine);
			int virtualColumn = buffer.GetVirtualColumn(base.StartLine, nColumn);
			int virtualColumn2 = buffer.GetVirtualColumn(base.StartLine, nColumn2);
			if (virtualColumn >= 0)
			{
				return new RectSelection(buffer, base.StartLine, virtualColumn, base.StartLine, virtualColumn2);
			}
		}
		else if (caret == base.End)
		{
			int nColumn3 = base.Start - buffer.GetLineStartOffset(base.StartLine);
			int nColumn4 = base.End - buffer.GetLineStartOffset(base.StartLine) - 1;
			int virtualColumn3 = buffer.GetVirtualColumn(base.StartLine, nColumn3);
			int virtualColumn4 = buffer.GetVirtualColumn(base.StartLine, nColumn4);
			if (virtualColumn4 >= virtualColumn3)
			{
				return new RectSelection(buffer, base.StartLine, virtualColumn3, base.StartLine, virtualColumn4);
			}
		}
		return null;
	}

	public override RectSelection CreateRectSelectionByMovingRight(Buffer buffer, int caret, out bool moveCaret)
	{
		moveCaret = true;
		if (base.StartLine != base.EndLine)
		{
			return null;
		}
		if (caret == base.Start)
		{
			int nColumn = base.Start - buffer.GetLineStartOffset(base.StartLine) + 1;
			int nColumn2 = base.End - buffer.GetLineStartOffset(base.StartLine);
			int virtualColumn = buffer.GetVirtualColumn(base.StartLine, nColumn);
			int virtualColumn2 = buffer.GetVirtualColumn(base.StartLine, nColumn2);
			if (virtualColumn <= virtualColumn2)
			{
				return new RectSelection(buffer, base.StartLine, virtualColumn, base.StartLine, virtualColumn2);
			}
		}
		else if (caret == base.End)
		{
			int nColumn3 = base.Start - buffer.GetLineStartOffset(base.StartLine);
			int nColumn4 = base.End - buffer.GetLineStartOffset(base.StartLine) + 1;
			int virtualColumn3 = buffer.GetVirtualColumn(base.StartLine, nColumn3);
			int virtualColumn4 = buffer.GetVirtualColumn(base.StartLine, nColumn4);
			return new RectSelection(buffer, base.StartLine, virtualColumn3, base.StartLine, virtualColumn4);
		}
		return null;
	}

	public override RectSelection CreateRectSelectionByMovingUp(Buffer buffer, int caret, out bool moveCaret)
	{
		moveCaret = true;
		if (base.StartLine != base.EndLine)
		{
			return null;
		}
		if (base.StartLine > 0)
		{
			int nColumn = base.Start - buffer.GetLineStartOffset(base.StartLine);
			int nColumn2 = base.End - buffer.GetLineStartOffset(base.StartLine);
			int virtualColumn = buffer.GetVirtualColumn(base.StartLine, nColumn);
			int virtualColumn2 = buffer.GetVirtualColumn(base.StartLine, nColumn2);
			return new RectSelection(buffer, base.StartLine - 1, virtualColumn, base.StartLine, virtualColumn2);
		}
		return null;
	}

	public override RectSelection CreateRectSelectionByMovingDown(Buffer buffer, int caret, out bool moveCaret)
	{
		moveCaret = true;
		if (base.StartLine != base.EndLine)
		{
			return null;
		}
		if (base.StartLine < buffer.LineCount - 1)
		{
			int nColumn = base.Start - buffer.GetLineStartOffset(base.StartLine);
			int nColumn2 = base.End - buffer.GetLineStartOffset(base.StartLine);
			int virtualColumn = buffer.GetVirtualColumn(base.StartLine, nColumn);
			int virtualColumn2 = buffer.GetVirtualColumn(base.StartLine, nColumn2);
			return new RectSelection(buffer, base.StartLine, virtualColumn, base.StartLine + 1, virtualColumn2);
		}
		return null;
	}
}
