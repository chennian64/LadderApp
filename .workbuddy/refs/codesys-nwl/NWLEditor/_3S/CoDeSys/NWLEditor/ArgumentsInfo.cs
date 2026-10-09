#define DEBUG
using System;
using System.Diagnostics;

namespace _3S.CoDeSys.NWLEditor;

public class ArgumentsInfo
{
	private long _lIdFocusedNetwork;

	private IdPosition _idPositionFocusedElement;

	private long[] _lIdSelectedNetworks;

	private IdPosition[] _idPositionSelectedElements;

	public long FocusedNetwork => _lIdFocusedNetwork;

	public IdPosition IdPositionFocusedElement => _idPositionFocusedElement;

	public long[] SelectedNetworks => _lIdSelectedNetworks;

	public IdPosition[] IdPositionsSelectedElements => _idPositionSelectedElements;

	public ArgumentsInfo(int iStart, string[] stArgs)
	{
		_lIdFocusedNetwork = Convert.ToInt64(stArgs[iStart]);
		string[] array = stArgs[1 + iStart].Split(',');
		Debug.Assert(array.Length == 2);
		_idPositionFocusedElement = new IdPosition(Convert.ToInt64(array[0]), Common.ToPosition(array[1]));
		string[] array2 = stArgs[2 + iStart].Split(new char[1] { ' ' }, StringSplitOptions.RemoveEmptyEntries);
		int num = ((!string.IsNullOrEmpty(stArgs[2 + iStart])) ? array2.Length : 0);
		_lIdSelectedNetworks = new long[num];
		for (int i = 0; i < num; i++)
		{
			_lIdSelectedNetworks[i] = Convert.ToInt64(array2[i]);
		}
		string[] array3 = stArgs[3 + iStart].Split(new char[1] { ' ' }, StringSplitOptions.RemoveEmptyEntries);
		int num2 = ((!string.IsNullOrEmpty(stArgs[3 + iStart])) ? array3.Length : 0);
		_idPositionSelectedElements = new IdPosition[num2];
		for (int j = 0; j < num2; j++)
		{
			array = array3[j].Split(',');
			Debug.Assert(array.Length == 2);
			_idPositionSelectedElements[j] = new IdPosition(Convert.ToInt64(array[0]), Common.ToPosition(array[1]));
		}
	}
}
