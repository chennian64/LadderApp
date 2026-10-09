using System;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls;

public abstract class Selection : ICloneable
{
	private int _nStart;

	private int _nEnd;

	private int _nStartLine;

	private int _nEndLine;

	public int Start
	{
		get
		{
			return _nStart;
		}
		set
		{
			_nStart = value;
		}
	}

	public int End
	{
		get
		{
			return _nEnd;
		}
		set
		{
			_nEnd = value;
		}
	}

	public int StartLine
	{
		get
		{
			return _nStartLine;
		}
		set
		{
			_nStartLine = value;
		}
	}

	public int EndLine
	{
		get
		{
			return _nEndLine;
		}
		set
		{
			_nEndLine = value;
		}
	}

	public Selection()
	{
	}

	public Selection(Selection s)
	{
		_nStart = s.Start;
		_nEnd = s.End;
	}

	public Selection(int nStart, int nEnd)
	{
		_nStart = nStart;
		_nEnd = nEnd;
	}

	public abstract int GetStart(Buffer buffer, int nLine);

	public abstract int GetEnd(Buffer buffer, int nLine);

	public abstract void GetText(Buffer buffer, LStringBuilder builder);

	public abstract int SetText(Buffer buffer, string stText);

	public abstract object Clone();

	public abstract RectSelection CreateRectSelectionByMovingLeft(Buffer buffer, int caret, out bool moveCaret);

	public abstract RectSelection CreateRectSelectionByMovingRight(Buffer buffer, int caret, out bool moveCaret);

	public abstract RectSelection CreateRectSelectionByMovingUp(Buffer buffer, int caret, out bool moveCaret);

	public abstract RectSelection CreateRectSelectionByMovingDown(Buffer buffer, int caret, out bool moveCaret);

	public bool Overlaps(Selection s)
	{
		if (_nStart < s.Start || _nStart > s.End)
		{
			if (_nEnd >= s.Start)
			{
				return _nEnd <= s.End;
			}
			return false;
		}
		return true;
	}
}
