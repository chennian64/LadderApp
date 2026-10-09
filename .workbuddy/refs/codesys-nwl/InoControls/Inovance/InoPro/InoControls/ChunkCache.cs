using System;
using System.Collections.Generic;
using System.Drawing;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls;

internal class ChunkCache
{
	private SynEdControl _control;

	private int _nFirstLine;

	private LineInfo[] _lineInfo;

	private int _nLastScreenLine;

	private int _nLastScreenLinePhysical;

	private bool _bNeedFullRepaint;

	private DisplayTokenHandler _displayTokenHandler = new DisplayTokenHandler();

	private SoftWrapTokenHandler _softWrapTokenHandler = new SoftWrapTokenHandler();

	private LList<Chunk> _tempList = new LList<Chunk>();

	public LineInfo[] LineInfo => _lineInfo;

	public int MaxHorizontalScrollWidth
	{
		get
		{
			int num = 0;
			for (int i = 0; i < _lineInfo.Length; i++)
			{
				LineInfo lineInfo = _lineInfo[i];
				if (lineInfo.ChunksValid && lineInfo.Width > num)
				{
					num = lineInfo.Width;
				}
			}
			return num;
		}
	}

	public ChunkCache(SynEdControl control)
	{
		_control = control;
	}

	public int FindScreenLineByOffset(int nLine, int nOffset)
	{
		if (nLine < _control.FirstPhysicalLine || nLine > _control.LastPhysicalLine)
		{
			return -1;
		}
		if (_control.Properties.Wrap != Wrap.Soft)
		{
			return _control.Buffer.FoldVisibilityManager.PhysicalToVirtual(nLine) - _nFirstLine;
		}
		if (nLine == _nLastScreenLinePhysical)
		{
			LineInfo lineInfo = _lineInfo[_nLastScreenLine];
			if (nOffset >= lineInfo.Offset && nOffset < lineInfo.Offset + lineInfo.Length)
			{
				UpdateChunksUpTo(_nLastScreenLine);
				return _nLastScreenLine;
			}
		}
		int num = -1;
		for (int i = 0; i < _lineInfo.Length; i++)
		{
			UpdateChunksUpTo(i);
			LineInfo lineInfo2 = _lineInfo[i];
			if (lineInfo2.ChunksValid && lineInfo2.PhysicalLine > nLine)
			{
				num = ((i != 0) ? (i - 1) : 0);
				break;
			}
			if (lineInfo2.ChunksValid && lineInfo2.PhysicalLine == nLine && nOffset >= lineInfo2.Offset && nOffset < lineInfo2.Offset + lineInfo2.Length)
			{
				num = i;
				break;
			}
		}
		if (num == -1)
		{
			return -1;
		}
		_nLastScreenLinePhysical = nLine;
		_nLastScreenLine = num;
		return num;
	}

	public void RecalculateVisibleLines()
	{
		_lineInfo = new LineInfo[_control.VisibleLineCount + 1];
		for (int i = 0; i < _lineInfo.Length; i++)
		{
			_lineInfo[i] = new LineInfo();
		}
		_nLastScreenLine = -1;
		_nLastScreenLinePhysical = -1;
	}

	public void SetFirstLine(int nFirstLine, int nFirstPhysicalLine, bool bBufferSwitch)
	{
		int num = -1;
		if (_lineInfo != null)
		{
			if (bBufferSwitch || (_control.Properties.Wrap == Wrap.Soft && nFirstPhysicalLine > _control.LastPhysicalLine) || (_control.Properties.Wrap != Wrap.Soft && Math.Abs(nFirstLine - _nFirstLine) >= _lineInfo.Length))
			{
				for (int i = 0; i < _lineInfo.Length; i++)
				{
					_lineInfo[i].ChunksValid = false;
				}
			}
			else if (nFirstLine > _nFirstLine)
			{
				bool flag = false;
				int num2 = 0;
				for (int j = 0; j < _lineInfo.Length; j++)
				{
					if (!_lineInfo[j].ChunksValid)
					{
						flag = true;
						break;
					}
					if (_lineInfo[j].PhysicalLine == nFirstPhysicalLine)
					{
						num2 = j;
						break;
					}
				}
				if (flag)
				{
					InvalidateAll();
				}
				else
				{
					int num3 = _lineInfo.Length - 1;
					while (num3 >= 0 && !_lineInfo[num3].LastSubregion)
					{
						_lineInfo[num3].ChunksValid = false;
						num3--;
					}
					if (num2 != _lineInfo.Length)
					{
						Array.Copy(_lineInfo, num2, _lineInfo, 0, _lineInfo.Length - num2);
					}
					for (int k = _lineInfo.Length - num2; k < _lineInfo.Length; k++)
					{
						_lineInfo[k] = new LineInfo();
					}
				}
			}
			else if (_nFirstLine > nFirstLine)
			{
				LList<LineInfo> lList = new LList<LineInfo>();
				for (int l = nFirstLine; l < _nFirstLine && l < _control.FoldVisibilityManager.VirtualLineCount; l++)
				{
					if (lList.Count >= _lineInfo.Length)
					{
						break;
					}
					int nPhysicalLine = _control.FoldVisibilityManager.VirtualToPhysical(l);
					_tempList.Clear();
					LineToChunkList(nPhysicalLine, _tempList);
					if (_tempList.Count == 0)
					{
						_tempList.Add(null);
					}
					GetLineInfosForPhysicalLine(nPhysicalLine, _tempList, lList);
				}
				if (lList.Count < _lineInfo.Length)
				{
					Array.Copy(_lineInfo, 0, _lineInfo, lList.Count, _lineInfo.Length - lList.Count);
				}
				int num4 = Math.Min(lList.Count, _lineInfo.Length);
				for (int m = 0; m < num4; m++)
				{
					_lineInfo[m] = lList[m];
				}
				num = num4 - 1;
			}
		}
		_nLastScreenLine = -1;
		_nLastScreenLinePhysical = -1;
		_nFirstLine = nFirstLine;
		if (num >= 0)
		{
			RaiseChunkCacheUpdateEvent(0, num);
		}
	}

	public void InvalidateAll()
	{
		for (int i = 0; i < _lineInfo.Length && _lineInfo[i].ChunksValid; i++)
		{
			_lineInfo[i].ChunksValid = false;
		}
		_nLastScreenLine = -1;
		_nLastScreenLinePhysical = -1;
	}

	public void InvalidateChunksFromScreenLine(int nScreenLine)
	{
		for (int i = nScreenLine; i < _lineInfo.Length; i++)
		{
			_lineInfo[i].ChunksValid = false;
		}
		_nLastScreenLine = -1;
		_nLastScreenLinePhysical = -1;
	}

	public void InvalidateChunksFromPhysicalLine(int nPhysicalLine)
	{
		int num = 0;
		while (true)
		{
			if (num < _lineInfo.Length && _lineInfo[num].ChunksValid)
			{
				if (_lineInfo[num].PhysicalLine >= nPhysicalLine)
				{
					break;
				}
				num++;
				continue;
			}
			return;
		}
		InvalidateChunksFromScreenLine(num);
	}

	public void LineToChunkList(int nPhysicalLine, IList<Chunk> listToFill)
	{
		if (_control.Properties.Wrap == Wrap.Soft)
		{
			TextArea textArea = _control.TextArea;
			Buffer buffer = _control.Buffer;
			string lineText = buffer.GetLineText(nPhysicalLine);
			_softWrapTokenHandler.Init(lineText, _control.Properties.SyntaxStyles, textArea, listToFill, _control.WrapMargin);
			if (textArea != null && textArea.IsHandleCreated)
			{
				using (Graphics graphics = textArea.CreateGraphics())
				{
					buffer.MarkTokens(nPhysicalLine, _softWrapTokenHandler, graphics);
				}
			}
		}
		else
		{
			Chunk chunk = LineToChunkList(nPhysicalLine);
			if (chunk != null)
			{
				listToFill.Add(chunk);
			}
		}
	}

	public Chunk LineToChunkList(int nPhysicalLine)
	{
		TextArea textArea = _control.TextArea;
		Buffer buffer = _control.Buffer;
		string lineText = buffer.GetLineText(nPhysicalLine);
		_displayTokenHandler.Init(lineText, _control.Properties.SyntaxStyles, textArea);
		if (textArea != null && textArea.IsHandleCreated)
		{
			using Graphics graphics = textArea.CreateGraphics();
			buffer.MarkTokens(nPhysicalLine, _displayTokenHandler, graphics);
		}
		return _displayTokenHandler.Chunks;
	}

	public Chunk LineToChunkListWithReleaseLock(int nPhysicalLine)
	{
		TextArea textArea = _control.TextArea;
		Buffer buffer = _control.Buffer;
		string lineText = buffer.GetLineText(nPhysicalLine);
		_displayTokenHandler.Init(lineText, _control.Properties.SyntaxStyles, textArea);
		if (textArea != null && textArea.IsHandleCreated)
		{
			using Graphics graphics = textArea.CreateGraphics();
			buffer.MarkTokensWithReleaseLock(nPhysicalLine, _displayTokenHandler, graphics);
		}
		return _displayTokenHandler.Chunks;
	}

	private void RaiseChunkCacheUpdateEvent(int firstSceenLine, int lastScreenLine)
	{
		if (firstSceenLine < 0)
		{
			return;
		}
		int num = -1;
		int endLine = -1;
		for (int i = firstSceenLine; i <= lastScreenLine; i++)
		{
			if (_lineInfo[i].PhysicalLine >= 0)
			{
				if (num < 0)
				{
					num = _lineInfo[i].PhysicalLine;
					endLine = _lineInfo[i].PhysicalLine;
				}
				else
				{
					endLine = _lineInfo[i].PhysicalLine;
				}
			}
		}
		if (num >= 0)
		{
			_control.RaiseChunkCacheUpdateEvent(new ChunkCacheUpdateEventArgs(num, endLine));
		}
	}

	public void UpdateChunksUpTo(int lastScreenLine)
	{
		if (_lineInfo == null)
		{
			return;
		}
		lastScreenLine = Math.Min(lastScreenLine, _lineInfo.Length - 1);
		if (_lineInfo[lastScreenLine].ChunksValid)
		{
			return;
		}
		int num = 0;
		for (int num2 = lastScreenLine; num2 >= 0; num2--)
		{
			if (_lineInfo[num2].ChunksValid)
			{
				num = num2 + 1;
				break;
			}
		}
		int num3;
		if (num == 0)
		{
			num3 = _control.FirstPhysicalLine;
		}
		else
		{
			int physicalLine = _lineInfo[num - 1].PhysicalLine;
			num3 = ((physicalLine != -1) ? _control.FoldVisibilityManager.GetNextVisibleLine(physicalLine) : (-1));
		}
		_tempList.Clear();
		int num4 = 0;
		int num5 = 0;
		for (int i = num; i <= lastScreenLine; i++)
		{
			try
			{
				Chunk chunk;
				if (_tempList.Count == 0)
				{
					if (num3 != -1 && i != num)
					{
						num3 = _control.FoldVisibilityManager.GetNextVisibleLine(num3);
					}
					if (num3 == -1)
					{
						_lineInfo[i].Chunks = null;
						_lineInfo[i].ChunksValid = true;
						_lineInfo[i].PhysicalLine = -1;
						continue;
					}
					LineToChunkList(num3, _tempList);
					_lineInfo[i].FirstSubregion = true;
					if (_tempList.Count == 0)
					{
						chunk = null;
						num4 = 0;
						num5 = 1;
					}
					else
					{
						chunk = _tempList[0];
						_tempList.RemoveAt(0);
						num4 = 0;
						num5 = ((_tempList.Count == 0) ? (_control.Buffer.GetLineLength(num3) - num4 + 1) : (_tempList[0].Offset - num4));
					}
					goto IL_01fe;
				}
				_lineInfo[i].FirstSubregion = false;
				chunk = _tempList[0];
				_tempList.RemoveAt(0);
				num4 = chunk.Offset;
				num5 = ((_tempList.Count == 0) ? (_control.Buffer.GetLineLength(num3) - num4 + 1) : (_tempList[0].Offset - num4));
				goto IL_01fe;
				IL_01fe:
				bool flag = _tempList.Count == 0;
				if (i == lastScreenLine && lastScreenLine != _lineInfo.Length - 1)
				{
					if (_lineInfo[i].PhysicalLine != num3 || _lineInfo[i].LastSubregion != flag)
					{
						lastScreenLine++;
						_bNeedFullRepaint = true;
					}
					else if (_tempList.Count != 0)
					{
						lastScreenLine++;
					}
				}
				_lineInfo[i].PhysicalLine = num3;
				_lineInfo[i].LastSubregion = flag;
				_lineInfo[i].Offset = num4;
				_lineInfo[i].Length = num5;
				_lineInfo[i].Chunks = chunk;
				_lineInfo[i].ChunksValid = true;
			}
			catch
			{
				_lineInfo[i].ChunksValid = true;
			}
		}
		RaiseChunkCacheUpdateEvent(num, lastScreenLine);
	}

	public LineInfo[] GetLineInfosForPhysicalLine(int nPhysicalLine)
	{
		_tempList.Clear();
		LineToChunkList(nPhysicalLine, _tempList);
		if (_tempList.Count == 0)
		{
			_tempList.Add(null);
		}
		LList<LineInfo> lList = new LList<LineInfo>(_tempList.Count);
		GetLineInfosForPhysicalLine(nPhysicalLine, _tempList, lList);
		LineInfo[] array = new LineInfo[lList.Count];
		lList.CopyTo(array);
		return array;
	}

	public bool GetAndResetNeedFullRepaint()
	{
		bool bNeedFullRepaint = _bNeedFullRepaint;
		_bNeedFullRepaint = false;
		return bNeedFullRepaint;
	}

	private void GetLineInfosForPhysicalLine(int nPhysicalLine, IList<Chunk> inList, IList<LineInfo> outList)
	{
		for (int i = 0; i < inList.Count; i++)
		{
			Chunk chunk = inList[i];
			LineInfo lineInfo = new LineInfo();
			lineInfo.PhysicalLine = nPhysicalLine;
			if (i == 0)
			{
				lineInfo.FirstSubregion = true;
				lineInfo.Offset = 0;
			}
			else
			{
				lineInfo.Offset = chunk.Offset;
			}
			if (i == inList.Count - 1)
			{
				lineInfo.LastSubregion = true;
				lineInfo.Length = _control.Buffer.GetLineLength(nPhysicalLine) - lineInfo.Offset + 1;
			}
			else
			{
				lineInfo.Length = inList[i + 1].Offset - lineInfo.Offset;
			}
			lineInfo.ChunksValid = true;
			lineInfo.Chunks = chunk;
			outList.Add(lineInfo);
		}
	}

	internal Token GetToken(int screenLine)
	{
		if (_lineInfo == null || screenLine < 0 || screenLine >= _lineInfo.Length)
		{
			return null;
		}
		return _lineInfo[screenLine].Chunks;
	}
}
