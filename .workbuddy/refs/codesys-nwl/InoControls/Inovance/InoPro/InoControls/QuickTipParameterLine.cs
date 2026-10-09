using System;
using System.Collections.Generic;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls;

public class QuickTipParameterLine
{
	private LList<QuickTipParameterCell> _parameterCells = new LList<QuickTipParameterCell>();

	public int ParameterCellCount => _parameterCells.Count;

	internal IEnumerable<QuickTipParameterCell> ParameterCells => _parameterCells;

	public void AddParameterCell(QuickTipParameterCell parameterCell)
	{
		if (parameterCell == null)
		{
			throw new ArgumentNullException("parameterCell");
		}
		_parameterCells.Add(parameterCell);
	}

	public override bool Equals(object obj)
	{
		if (!(obj is QuickTipParameterLine quickTipParameterLine))
		{
			return false;
		}
		if (_parameterCells.Count != quickTipParameterLine._parameterCells.Count)
		{
			return false;
		}
		for (int i = 0; i < _parameterCells.Count; i++)
		{
			if (!_parameterCells[i].Equals(quickTipParameterLine._parameterCells[i]))
			{
				return false;
			}
		}
		return true;
	}

	public override int GetHashCode()
	{
		int num = GetType().GetHashCode();
		foreach (QuickTipParameterCell parameterCell in _parameterCells)
		{
			num ^= parameterCell.GetHashCode();
		}
		return num;
	}

	public QuickTipParameterCell GetParameterCell(int index)
	{
		return _parameterCells[index];
	}
}
