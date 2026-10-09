using System;
using System.Drawing;

namespace Inovance.InoPro.InoControls;

public class Mark : TextAreaExtension
{
	private TextArea _textArea;

	private SynEdControl _control;

	public Mark(TextArea textArea)
	{
		if (textArea == null)
		{
			throw new ArgumentNullException("textArea");
		}
		_textArea = textArea;
		_control = _textArea.Owner;
	}

	public override void PaintValidLine(Graphics g, int nScreenLine, int nPhysicalLine, int nStart, int nEnd, int y)
	{
		if (_control.Buffer.OffsetManager.Marks.Length != 0)
		{
			for (int num = _control.Buffer.OffsetManager.Marks.Length - 1; num >= 0; num--)
			{
				Paint(g, nScreenLine, nPhysicalLine, nStart, nEnd, y, _control.Buffer.OffsetManager.Marks[num]);
			}
		}
	}

	private void Paint(Graphics g, int nScreenLine, int nPhysicalLine, int nStart, int nEnd, int y, MarkRange mark)
	{
		if (nEnd > mark.Offset && nStart <= mark.Offset + mark.Length)
		{
			int num = _control.FindScreenLineByOffset(mark.Offset);
			int num2 = _control.FindScreenLineByOffset(mark.Offset + mark.Length);
			int lineStartOffset = _control.Buffer.GetLineStartOffset(nPhysicalLine);
			int lineEndOffset = _control.Buffer.GetLineEndOffset(nPhysicalLine);
			int num3 = 0;
			int num4 = 0;
			if (num == num2 && num != -1)
			{
				num3 = ((Point)_control.OffsetToXY(nPhysicalLine, mark.Offset - lineStartOffset)).X;
				num4 = ((Point)_control.OffsetToXY(nPhysicalLine, mark.Offset + mark.Length - lineStartOffset)).X;
			}
			else if (nScreenLine == num)
			{
				num3 = ((Point)_control.OffsetToXY(nPhysicalLine, mark.Offset - lineStartOffset)).X;
				num4 = ((Point)_control.OffsetToXY(nPhysicalLine, lineEndOffset - lineStartOffset)).X;
			}
			else if (nScreenLine == num2)
			{
				int startSpaces = GetStartSpaces(nPhysicalLine);
				num3 = ((Point)_control.OffsetToXY(nPhysicalLine, startSpaces)).X;
				num4 = ((Point)_control.OffsetToXY(nPhysicalLine, mark.Offset + mark.Length - lineStartOffset)).X;
			}
			else
			{
				int startSpaces2 = GetStartSpaces(nPhysicalLine);
				num3 = ((Point)_control.OffsetToXY(nPhysicalLine, startSpaces2)).X;
				num4 = ((Point)_control.OffsetToXY(nPhysicalLine, lineEndOffset - lineStartOffset + startSpaces2)).X;
			}
			num3 = Math.Max(0, num3);
			num4 = Math.Max(0, num4);
			g.FillRectangle(rect: new Rectangle(num3, y, num4 - num3, _textArea.LineHeight), brush: mark.Brush);
		}
	}

	private int GetStartSpaces(int nLine)
	{
		string lineText = _control.Buffer.GetLineText(nLine);
		int num = 0;
		for (int i = 0; i < lineText.Length && (lineText[i] == ' ' || lineText[i] == '\t'); i++)
		{
			num++;
		}
		return num;
	}
}
