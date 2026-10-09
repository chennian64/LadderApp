using System;

namespace Inovance.InoPro.InoControls;

internal class FoldVisibilityManager
{
	private bool _bNarrowed;

	private Buffer _buffer;

	private SynEdControl _control;

	private int _nLastPhysicalLine = -1;

	private int _nLastVirtualLine = -1;

	private OffsetManager _offsetMgr;

	public int FirstVisibleLine
	{
		get
		{
			try
			{
				_buffer.ReadLock();
				for (int i = 0; i < _buffer.LineCount; i++)
				{
					if (_offsetMgr.IsLineVisible(i))
					{
						return i;
					}
				}
				return -1;
			}
			finally
			{
				_buffer.ReadUnlock();
			}
		}
	}

	public bool IsNarrowed => _bNarrowed;

	public int LastVisibleLine
	{
		get
		{
			try
			{
				_buffer.ReadLock();
				for (int num = _buffer.LineCount - 1; num >= 0; num--)
				{
					if (_offsetMgr.IsLineVisible(num))
					{
						return num;
					}
				}
			}
			finally
			{
				_buffer.ReadUnlock();
			}
			return -1;
		}
	}

	public int VirtualLineCount => _offsetMgr.VirtualLineCount;

	public FoldVisibilityManager(Buffer buffer, OffsetManager offsetMgr, SynEdControl control)
	{
		_buffer = buffer;
		_offsetMgr = offsetMgr;
		_control = control;
	}

	public void CollapseFold(int nLine)
	{
		int num = 0;
		int num2 = _buffer.LineCount - 1;
		try
		{
			_buffer.WriteLock();
			if (nLine != 0 && nLine != _offsetMgr.LineCount - 1 && _buffer.IsFoldStart(nLine) && !_offsetMgr.IsLineVisible(nLine + 1))
			{
				nLine--;
			}
			int foldLevel = _buffer.GetFoldLevel(nLine);
			if (nLine != _buffer.LineCount - 1 && _buffer.GetFoldLevel(nLine + 1) > foldLevel)
			{
				num = nLine + 1;
				for (int i = nLine + 1; i < _buffer.LineCount; i++)
				{
					if (_buffer.GetFoldLevel(i) <= foldLevel)
					{
						num2 = i - 1;
						break;
					}
				}
			}
			else
			{
				bool flag = false;
				for (int num3 = nLine - 1; num3 >= 0; num3--)
				{
					if (_buffer.GetFoldLevel(num3) < foldLevel)
					{
						num = num3 + 1;
						flag = true;
						break;
					}
				}
				if (!flag)
				{
					return;
				}
				for (int j = nLine + 1; j < _buffer.LineCount; j++)
				{
					if (_buffer.GetFoldLevel(j) < foldLevel)
					{
						num2 = j - 1;
						break;
					}
				}
			}
			int num4 = num2 - num + 1;
			for (int k = num; k <= num2; k++)
			{
				if (_offsetMgr.IsLineVisible(k))
				{
					_offsetMgr.SetLineVisible(k, bVisible: false);
				}
				else
				{
					num4--;
				}
			}
			_offsetMgr.SetExplicitlyCollapsed(num - 1, explicitlyCollapsed: true);
			_offsetMgr.VirtualLineCount -= num4;
		}
		finally
		{
			_buffer.WriteUnlock();
		}
		FoldStructureChanged();
		int num5 = PhysicalToVirtual(num);
		if (_control.FirstLine > num5)
		{
			_control.FirstLine = num5 - _control.Properties.ElectricBorders;
		}
	}

	public void CollapseAllFolds()
	{
		int caretLine = _control.CaretLine;
		try
		{
			int num = 0;
			_buffer.WriteLock();
			for (int i = 0; i < _buffer.LineCount; i++)
			{
				if (_buffer.GetFoldLevel(i) == 0)
				{
					num++;
					continue;
				}
				_offsetMgr.SetLineVisible(i, bVisible: false);
				_offsetMgr.SetExplicitlyCollapsed(i, explicitlyCollapsed: true);
			}
			_offsetMgr.VirtualLineCount = num;
		}
		finally
		{
			_buffer.WriteUnlock();
		}
		FoldStructureChanged();
		int num2 = PhysicalToVirtual(caretLine);
		if (_control.FirstLine > num2)
		{
			_control.FirstLine = num2 - _control.Properties.ElectricBorders;
		}
	}

	public void ExpandAllFolds()
	{
		try
		{
			_buffer.WriteLock();
			_bNarrowed = false;
			if (_offsetMgr.VirtualLineCount != _buffer.LineCount)
			{
				_offsetMgr.VirtualLineCount = _buffer.LineCount;
				for (int i = 0; i < _buffer.LineCount; i++)
				{
					_offsetMgr.SetLineVisible(i, bVisible: true);
					_offsetMgr.SetExplicitlyCollapsed(i, explicitlyCollapsed: false);
				}
				FoldStructureChanged();
			}
		}
		finally
		{
			_buffer.WriteUnlock();
		}
	}

	public int ExpandFold(int nLine, bool bFully)
	{
		int num = -1;
		int num2 = 0;
		int num3 = nLine + 1;
		int num4 = _buffer.LineCount - 1;
		if (num3 > num4)
		{
			return -1;
		}
		try
		{
			_buffer.WriteLock();
			_offsetMgr.SetExplicitlyCollapsed(nLine, explicitlyCollapsed: false);
			int foldLevel = _buffer.GetFoldLevel(nLine);
			for (int i = num3; i <= num4; i++)
			{
				if (_buffer.GetFoldLevel(i) <= foldLevel)
				{
					num4 = i;
					break;
				}
			}
			for (int j = num3; j <= num4; j++)
			{
				if (num == -1 && j != 0 && _buffer.GetFoldLevel(j) > foldLevel && _buffer.IsFoldStart(j - 1))
				{
					num = j - 1;
				}
				if (_offsetMgr.IsLineVisible(j))
				{
					continue;
				}
				int parentLine = _buffer.GetParentLine(j);
				bool flag = _offsetMgr.IsExplicitlyCollapsed(parentLine);
				if (bFully || (_offsetMgr.IsLineVisible(parentLine) && !flag))
				{
					num2++;
					_offsetMgr.SetLineVisible(j, bVisible: true);
					if (bFully && _offsetMgr.IsExplicitlyCollapsed(j))
					{
						_offsetMgr.SetExplicitlyCollapsed(j, explicitlyCollapsed: false);
					}
				}
			}
			_offsetMgr.VirtualLineCount += num2;
		}
		finally
		{
			_buffer.WriteUnlock();
		}
		FoldStructureChanged();
		int num5 = PhysicalToVirtual(num3);
		int firstLine = _control.FirstLine;
		int visibleLineCount = _control.VisibleLineCount;
		if (num5 + num2 >= firstLine + visibleLineCount && num2 < visibleLineCount - 1)
		{
			_control.FirstLine = num5 + num2 - visibleLineCount + 1;
		}
		return num;
	}

	public void ExpandFolds(int nFoldLevel)
	{
		try
		{
			_buffer.WriteLock();
			_bNarrowed = false;
			_offsetMgr.VirtualLineCount = _buffer.LineCount;
			nFoldLevel = (nFoldLevel - 1) * _buffer.Properties.IndentSize + 1;
			int num = 0;
			bool flag = false;
			for (int i = 0; i < _buffer.LineCount; i++)
			{
				if (!flag || _buffer.GetFoldLevel(i) < nFoldLevel)
				{
					flag = true;
					_offsetMgr.SetLineVisible(i, bVisible: true);
					num++;
				}
				else
				{
					_offsetMgr.SetLineVisible(i, bVisible: false);
				}
			}
			_offsetMgr.VirtualLineCount = num;
		}
		finally
		{
			_buffer.WriteUnlock();
		}
		FoldStructureChanged();
	}

	internal void ExpandFold(int startLine, int endLine)
	{
		try
		{
			_buffer.WriteLock();
			int num = 0;
			for (int i = startLine; i <= endLine; i++)
			{
				if (!_offsetMgr.IsLineVisible(i))
				{
					num++;
					_offsetMgr.SetLineVisible(i, bVisible: true);
				}
			}
			_offsetMgr.VirtualLineCount += num;
		}
		finally
		{
			_buffer.WriteUnlock();
		}
		FoldStructureChanged();
	}

	private void FoldStructureChanged()
	{
		_nLastPhysicalLine = -1;
		_nLastVirtualLine = -1;
		_control.FoldStructureChanged();
	}

	public int GetNextVisibleLine(int nLine)
	{
		try
		{
			_buffer.ReadLock();
			if (nLine < 0 || nLine >= _offsetMgr.LineCount)
			{
				throw new ArgumentOutOfRangeException("nLine");
			}
			for (int i = nLine + 1; i < _buffer.LineCount; i++)
			{
				if (_offsetMgr.IsLineVisible(i))
				{
					return i;
				}
			}
			return -1;
		}
		finally
		{
			_buffer.ReadUnlock();
		}
	}

	public int GetPrevVisibleLine(int nLine)
	{
		try
		{
			_buffer.ReadLock();
			if (nLine < 0 || nLine >= _offsetMgr.LineCount)
			{
				throw new ArgumentOutOfRangeException("nLine");
			}
			for (int num = nLine - 1; num >= 0; num--)
			{
				if (_offsetMgr.IsLineVisible(num))
				{
					return num;
				}
			}
			return -1;
		}
		finally
		{
			_buffer.ReadUnlock();
		}
	}

	public void Invalidate(int nStartLine)
	{
		if (_nLastPhysicalLine >= nStartLine)
		{
			_nLastPhysicalLine = -1;
			_nLastVirtualLine = -1;
		}
		_offsetMgr.InvalidateFoldLevel(nStartLine);
	}

	public bool IsLineVisible(int nLine)
	{
		try
		{
			_buffer.ReadLock();
			if (nLine < 0 || nLine >= _offsetMgr.LineCount)
			{
				return false;
			}
			return _offsetMgr.IsLineVisible(nLine);
		}
		finally
		{
			_buffer.ReadUnlock();
		}
	}

	public void Narrow(int nStartLine, int nEndLine)
	{
		try
		{
			_buffer.WriteLock();
			if (nStartLine > nEndLine || nStartLine < 0 || nEndLine >= _offsetMgr.LineCount)
			{
				throw new ArgumentOutOfRangeException("nStartLine, nEndLine");
			}
			if (nStartLine < FirstVisibleLine || nEndLine > LastVisibleLine)
			{
				ExpandAllFolds();
			}
			else if (nStartLine != _offsetMgr.LineCount - 1 && !_offsetMgr.IsLineVisible(nStartLine + 1))
			{
				ExpandFold(nStartLine, bFully: false);
			}
			int num = _offsetMgr.VirtualLineCount;
			for (int i = 0; i < nStartLine; i++)
			{
				if (_offsetMgr.IsLineVisible(i))
				{
					num--;
					_offsetMgr.SetLineVisible(i, bVisible: false);
				}
			}
			for (int j = nEndLine + 1; j < _buffer.LineCount; j++)
			{
				if (_offsetMgr.IsLineVisible(j))
				{
					num--;
					_offsetMgr.SetLineVisible(j, bVisible: false);
				}
			}
			_offsetMgr.VirtualLineCount = num;
			_bNarrowed = true;
		}
		finally
		{
			_buffer.WriteUnlock();
		}
		FoldStructureChanged();
	}

	public int PhysicalToVirtual(int nLine)
	{
		try
		{
			_buffer.ReadLock();
			if (nLine < 0 || nLine >= _offsetMgr.LineCount)
			{
				throw new ArgumentOutOfRangeException("nLine");
			}
			if (VirtualLineCount == _buffer.LineCount)
			{
				return nLine;
			}
			while (!_offsetMgr.IsLineVisible(nLine) && nLine > 0)
			{
				nLine--;
			}
			if (nLine == 0 && !_offsetMgr.IsLineVisible(nLine))
			{
				return 0;
			}
			if (_nLastPhysicalLine != -1 && nLine > _nLastPhysicalLine)
			{
				while (_nLastPhysicalLine != nLine)
				{
					if (_offsetMgr.IsLineVisible(_nLastPhysicalLine))
					{
						_nLastVirtualLine++;
					}
					if (_nLastPhysicalLine == _buffer.LineCount - 1)
					{
						break;
					}
					_nLastPhysicalLine++;
				}
			}
			else if (nLine < _nLastPhysicalLine && _nLastPhysicalLine - nLine > nLine)
			{
				while (_nLastPhysicalLine != nLine)
				{
					if (_offsetMgr.IsLineVisible(_nLastPhysicalLine))
					{
						_nLastVirtualLine--;
					}
					if (_nLastPhysicalLine == 0)
					{
						break;
					}
					_nLastPhysicalLine--;
				}
			}
			else if (_nLastPhysicalLine != nLine)
			{
				_nLastPhysicalLine = 0;
				while (!_offsetMgr.IsLineVisible(_nLastPhysicalLine))
				{
					_nLastPhysicalLine++;
				}
				for (_nLastVirtualLine = 0; _nLastPhysicalLine != nLine; _nLastPhysicalLine++)
				{
					if (_offsetMgr.IsLineVisible(_nLastPhysicalLine))
					{
						_nLastVirtualLine++;
					}
					if (_nLastPhysicalLine == _buffer.LineCount - 1)
					{
						break;
					}
				}
			}
			if (_nLastVirtualLine < 0 || _nLastVirtualLine >= _offsetMgr.VirtualLineCount)
			{
				throw new IndexOutOfRangeException("_nLastVirtualLine");
			}
			return _nLastVirtualLine;
		}
		finally
		{
			_buffer.ReadUnlock();
		}
	}

	public int VirtualToPhysical(int nLine)
	{
		try
		{
			_buffer.ReadLock();
			if (nLine < 0 || nLine >= _offsetMgr.VirtualLineCount)
			{
				throw new ArgumentOutOfRangeException("nLine");
			}
			if (VirtualLineCount == _buffer.LineCount)
			{
				return nLine;
			}
			if (_nLastVirtualLine != -1 && nLine > _nLastVirtualLine)
			{
				while (true)
				{
					if (_offsetMgr.IsLineVisible(_nLastPhysicalLine))
					{
						if (_nLastVirtualLine == nLine)
						{
							break;
						}
						_nLastVirtualLine++;
					}
					if (_nLastPhysicalLine == _buffer.LineCount - 1)
					{
						break;
					}
					_nLastPhysicalLine++;
				}
			}
			else if (nLine < _nLastVirtualLine && _nLastVirtualLine - nLine > nLine)
			{
				while (true)
				{
					if (_offsetMgr.IsLineVisible(_nLastPhysicalLine))
					{
						if (_nLastVirtualLine == nLine)
						{
							break;
						}
						_nLastVirtualLine--;
					}
					if (_nLastPhysicalLine == 0)
					{
						break;
					}
					_nLastPhysicalLine--;
				}
			}
			else if (_nLastVirtualLine != nLine)
			{
				_nLastPhysicalLine = 0;
				while (!_offsetMgr.IsLineVisible(_nLastPhysicalLine))
				{
					_nLastPhysicalLine++;
				}
				for (_nLastVirtualLine = 0; _nLastPhysicalLine != _buffer.LineCount - 1; _nLastPhysicalLine++)
				{
					if (_offsetMgr.IsLineVisible(_nLastPhysicalLine))
					{
						if (_nLastVirtualLine == nLine)
						{
							break;
						}
						_nLastVirtualLine++;
					}
				}
			}
			if (_nLastPhysicalLine < 0 || _nLastPhysicalLine >= _buffer.LineCount)
			{
				throw new IndexOutOfRangeException("_nLastPhysicalLine");
			}
			return _nLastPhysicalLine;
		}
		finally
		{
			_buffer.ReadUnlock();
		}
	}
}
