using System;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls.SynEd;

public class RegionManager
{
	private LDictionary<int, int> _lineToRegionCache = new LDictionary<int, int>();

	private Buffer _buffer;

	private readonly string _stRegionPragma = "{region";

	private readonly string _stEndRegionPragma = "{endregion";

	public RegionManager(Buffer buffer)
	{
		if (buffer == null)
		{
			throw new ArgumentException("buffer");
		}
		_buffer = buffer;
	}

	public void Clear()
	{
		_lineToRegionCache.Clear();
	}

	public int GetOpenRegions(int nLine)
	{
		int value = 0;
		_lineToRegionCache.TryGetValue(nLine, out value);
		return value;
	}

	public void Validate(int nLine)
	{
		Clear();
		int nResult = 0;
		int num = _buffer.LineCount - 1;
		string text = _buffer.GetText(0, _buffer.GetLineStartOffset(num));
		if (!string.IsNullOrEmpty(text) && text.Contains(_stRegionPragma))
		{
			for (int i = 0; i < num; i++)
			{
				string lineText = _buffer.GetLineText(i);
				GetOpenRegions(lineText, ref nResult);
				_lineToRegionCache[i] = nResult;
			}
		}
	}

	private void GetOpenRegions(string stLine, ref int nResult)
	{
		if (stLine.ToLower().Contains(_stRegionPragma))
		{
			nResult++;
		}
		else if (stLine.ToLower().Contains(_stEndRegionPragma))
		{
			nResult--;
		}
	}
}
