using System;
using System.Collections.Generic;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls;

internal class OffsetManager
{
	[Flags]
	private enum Flags : byte
	{
		Visible = 1,
		FoldLevelValid = 2,
		ContextValid = 4,
		ExplicitlyCollapsed = 8
	}

	private Buffer _buffer;

	private int[] _endOffsets = new int[1] { 1 };

	private short[] _foldLevels = new short[1];

	private Flags[] _flags = new Flags[1] { Flags.Visible };

	private object[] _lineContext = new object[1];

	private int _nLineCount = 1;

	private int _nVirtualLineCount = 1;

	private int _nGapLine = -1;

	private int _nGapWidth;

	private LList<MarkRange> _marks = new LList<MarkRange>();

	public int LineCount => _nLineCount;

	public int VirtualLineCount
	{
		get
		{
			return _nVirtualLineCount;
		}
		set
		{
			_nVirtualLineCount = value;
		}
	}

	public MarkRange[] Marks => _marks.ToArray();

	public OffsetManager(Buffer buffer)
	{
		_buffer = buffer;
	}

	public int FindLineByOffset(int nOffset)
	{
		int num = 0;
		int num2 = _nLineCount - 1;
		while (true)
		{
			switch (num2 - num)
			{
			case 0:
				if (GetLineEndOffset(num) <= nOffset)
				{
					return num + 1;
				}
				return num;
			case 1:
				if (GetLineEndOffset(num) <= nOffset)
				{
					if (GetLineEndOffset(num2) <= nOffset)
					{
						return num2 + 1;
					}
					return num2;
				}
				return num;
			}
			int num3 = (num + num2) / 2;
			int lineEndOffset = GetLineEndOffset(num3);
			if (lineEndOffset == nOffset)
			{
				return num3 + 1;
			}
			if (lineEndOffset < nOffset)
			{
				num = num3 + 1;
			}
			else
			{
				num2 = num3 - 1;
			}
		}
	}

	public int GetLineEndOffset(int nLine)
	{
		int num = _endOffsets[nLine];
		if (_nGapLine != -1 && nLine >= _nGapLine)
		{
			return num + _nGapWidth;
		}
		return num;
	}

	public bool IsFoldLevelValid(int nLine)
	{
		if (_nGapLine != -1 && nLine >= _nGapLine)
		{
			return false;
		}
		return (_flags[nLine] & Flags.FoldLevelValid) != 0;
	}

	public void InvalidateFoldLevel(int nLine)
	{
		for (int i = nLine; i < _flags.Length; i++)
		{
			_flags[i] &= ~Flags.FoldLevelValid;
		}
	}

	public int GetFoldLevel(int nLine)
	{
		return _foldLevels[nLine];
	}

	public void SetFoldLevel(int nLine, int nLevel)
	{
		if (_nGapLine != -1 && nLine >= _nGapLine)
		{
			MoveGap(nLine + 1, 0);
		}
		_foldLevels[nLine] = (short)nLevel;
		_flags[nLine] |= Flags.FoldLevelValid;
	}

	public bool IsLineVisible(int nLine)
	{
		return (_flags[nLine] & Flags.Visible) != 0;
	}

	public void SetLineVisible(int nLine, bool bVisible)
	{
		if (bVisible)
		{
			_flags[nLine] |= Flags.Visible;
		}
		else
		{
			_flags[nLine] &= ~Flags.Visible;
		}
	}

	public bool IsExplicitlyCollapsed(int line)
	{
		return (_flags[line] & Flags.ExplicitlyCollapsed) != 0;
	}

	public void SetExplicitlyCollapsed(int line, bool explicitlyCollapsed)
	{
		if (explicitlyCollapsed)
		{
			_flags[line] |= Flags.ExplicitlyCollapsed;
		}
		else
		{
			_flags[line] &= ~Flags.ExplicitlyCollapsed;
		}
	}

	public bool IsLineContextValid(int nLine)
	{
		if (_nGapLine != -1 && nLine >= _nGapLine)
		{
			return false;
		}
		return (_flags[nLine] & Flags.ContextValid) != 0;
	}

	public void InvalidateLineContext(int nLine, bool bfirstEnter = false)
	{
		if (bfirstEnter)
		{
			for (int i = nLine; i < _flags.Length; i++)
			{
				_flags[i] &= ~Flags.ContextValid;
			}
		}
		else if (nLine < _flags.Length)
		{
			_flags[nLine] &= ~Flags.ContextValid;
		}
	}

	public object GetLineContext(int nLine)
	{
		return _lineContext[nLine];
	}

	public void SetLineContext(int nLine, object context)
	{
		if (_nGapLine != -1 && nLine >= _nGapLine)
		{
			MoveGap(nLine + 1, 0);
		}
		_lineContext[nLine] = context;
		_flags[nLine] |= Flags.ContextValid;
	}

	public void ContentInserted(int nStartLine, int nOffset, int nNumLines, int nLength, IList<int> endOffsetList)
	{
		int num = nStartLine + nNumLines;
		if (nNumLines > 0)
		{
			MoveGap(-1, 0);
			_nLineCount += nNumLines;
			if (_endOffsets.Length <= _nLineCount)
			{
				int[] array = new int[2 * _nLineCount + 1];
				Array.Copy(_endOffsets, 0, array, 0, _endOffsets.Length);
				_endOffsets = array;
				short[] array2 = new short[2 * _nLineCount + 1];
				Array.Copy(_foldLevels, 0, array2, 0, _foldLevels.Length);
				_foldLevels = array2;
				Flags[] array3 = new Flags[2 * _nLineCount + 1];
				Array.Copy(_flags, 0, array3, 0, _flags.Length);
				_flags = array3;
				object[] array4 = new object[2 * _nLineCount + 1];
				Array.Copy(_lineContext, 0, array4, 0, _lineContext.Length);
				_lineContext = array4;
			}
			Array.Copy(_endOffsets, nStartLine, _endOffsets, num, _nLineCount - num);
			Array.Copy(_foldLevels, nStartLine, _foldLevels, num, _nLineCount - num);
			Array.Copy(_flags, nStartLine, _flags, num, _nLineCount - num);
			Array.Copy(_lineContext, nStartLine, _lineContext, num, _nLineCount - num);
			int foldLevel = _buffer.GetFoldLevel(nStartLine);
			bool flag = true;
			for (int num2 = nStartLine; num2 > 0; num2--)
			{
				if (_buffer.GetFoldLevel(num2) < foldLevel)
				{
					flag = (_flags[num2] & Flags.Visible) != 0;
					break;
				}
			}
			for (int i = 0; i < nNumLines; i++)
			{
				_endOffsets[nStartLine + i] = nOffset + endOffsetList[i] + 1;
				if (flag)
				{
					_flags[nStartLine + i] |= Flags.Visible;
				}
			}
			if (flag)
			{
				_nVirtualLineCount += nNumLines;
			}
		}
		MoveGap(num, nLength);
		UpdateMarksForInsert(nOffset, nLength);
	}

	public void ContentRemoved(int nStartLine, int nOffset, int nNumLines, int nLength)
	{
		for (int i = 0; i < nNumLines; i++)
		{
			if ((_flags[nStartLine + i] & Flags.Visible) != 0)
			{
				_nVirtualLineCount--;
			}
		}
		if (nNumLines > 0)
		{
			MoveGap(-1, 0);
			_nLineCount -= nNumLines;
			Array.Copy(_endOffsets, nStartLine + nNumLines, _endOffsets, nStartLine, _nLineCount - nStartLine);
			Array.Copy(_foldLevels, nStartLine + nNumLines, _foldLevels, nStartLine, _nLineCount - nStartLine);
			Array.Copy(_flags, nStartLine + nNumLines, _flags, nStartLine, _nLineCount - nStartLine);
			Array.Copy(_lineContext, nStartLine + nNumLines, _lineContext, nStartLine, _nLineCount - nStartLine);
		}
		MoveGap(nStartLine, -nLength);
		UpdateMarksForRemove(nOffset, nLength);
	}

	public void LineInfoChangedFrom(int nStartLine)
	{
		MoveGap(nStartLine, 0);
	}

	public MarkRange AddMark(int nOffset, int nLength)
	{
		MarkRange markRange = new MarkRange(_buffer, nOffset, nLength);
		_marks.Add(markRange);
		return markRange;
	}

	public void RemoveMark(int nOffset, int nLength)
	{
		for (int num = _marks.Count - 1; num >= 0; num--)
		{
			MarkRange markRange = _marks[num];
			if (markRange.Offset == nOffset && markRange.Length == nLength)
			{
				_marks.RemoveAt(num);
			}
		}
	}

	public void ClearMarks()
	{
		_marks.Clear();
	}

	private void UpdateMarksForInsert(int nOffset, int nLength)
	{
		foreach (MarkRange mark in _marks)
		{
			mark.ContentInserted(nOffset, nLength);
		}
	}

	private void UpdateMarksForRemove(int nOffset, int nLength)
	{
		for (int num = _marks.Count - 1; num >= 0; num--)
		{
			MarkRange markRange = _marks[num];
			markRange.ContentRemoved(nOffset, nLength);
			if (markRange.Length == 0)
			{
				_marks.RemoveAt(num);
			}
		}
	}

	private void SetLineEndOffset(int nLine, int nEnd)
	{
		_endOffsets[nLine] = nEnd;
		_flags[nLine] &= ~(Flags.FoldLevelValid | Flags.ContextValid);
	}

	private void MoveGap(int nNewGapLine, int nNewGapWidth)
	{
		if (_nGapLine == -1)
		{
			_nGapWidth = nNewGapWidth;
		}
		else if (nNewGapLine == -1)
		{
			for (int i = _nGapLine; i < _nLineCount; i++)
			{
				SetLineEndOffset(i, GetLineEndOffset(i));
			}
			_nGapWidth = nNewGapWidth;
		}
		else if (nNewGapLine < _nGapLine)
		{
			for (int j = nNewGapLine; j < _nGapLine; j++)
			{
				SetLineEndOffset(j, GetLineEndOffset(j) - _nGapWidth);
			}
			_nGapWidth += nNewGapWidth;
		}
		else
		{
			for (int k = _nGapLine; k < nNewGapLine; k++)
			{
				SetLineEndOffset(k, GetLineEndOffset(k));
			}
			_nGapWidth += nNewGapWidth;
		}
		if (nNewGapLine == _nLineCount)
		{
			_nGapLine = -1;
		}
		else
		{
			_nGapLine = nNewGapLine;
		}
	}
}
