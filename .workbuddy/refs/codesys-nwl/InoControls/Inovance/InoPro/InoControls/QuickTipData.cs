using System;
using System.Collections.Generic;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls;

public class QuickTipData
{
	private LList<QuickTipHeaderLine> _headerLines = new LList<QuickTipHeaderLine>();

	private LList<QuickTipParameterLine> _parameterLines = new LList<QuickTipParameterLine>();

	public int HeaderLineCount => _headerLines.Count;

	internal IEnumerable<QuickTipHeaderLine> HeaderLines => _headerLines;

	public int ParameterLineCount => _parameterLines.Count;

	internal IEnumerable<QuickTipParameterLine> ParameterLines => _parameterLines;

	public void AddHeaderLine(QuickTipHeaderLine headerLine)
	{
		if (headerLine == null)
		{
			throw new ArgumentNullException("headerLine");
		}
		_headerLines.Add(headerLine);
	}

	public void AddParameterLine(QuickTipParameterLine parameterLine)
	{
		if (parameterLine == null)
		{
			throw new ArgumentNullException("parameterLine");
		}
		_parameterLines.Add(parameterLine);
	}

	public override bool Equals(object obj)
	{
		if (!(obj is QuickTipData quickTipData))
		{
			return false;
		}
		if (_headerLines.Count != quickTipData._headerLines.Count)
		{
			return false;
		}
		for (int i = 0; i < _headerLines.Count; i++)
		{
			if (!_headerLines[i].Equals(quickTipData._headerLines[i]))
			{
				return false;
			}
		}
		if (_parameterLines.Count != quickTipData._parameterLines.Count)
		{
			return false;
		}
		for (int j = 0; j < _parameterLines.Count; j++)
		{
			if (!_parameterLines[j].Equals(quickTipData._parameterLines[j]))
			{
				return false;
			}
		}
		return true;
	}

	public override int GetHashCode()
	{
		int num = GetType().GetHashCode();
		foreach (QuickTipHeaderLine headerLine in _headerLines)
		{
			num ^= headerLine.GetHashCode();
		}
		foreach (QuickTipParameterLine parameterLine in _parameterLines)
		{
			num ^= parameterLine.GetHashCode();
		}
		return num;
	}

	public QuickTipHeaderLine GetHeaderLine(int index)
	{
		return _headerLines[index];
	}

	public QuickTipParameterLine GetParameterLine(int index)
	{
		return _parameterLines[index];
	}
}
