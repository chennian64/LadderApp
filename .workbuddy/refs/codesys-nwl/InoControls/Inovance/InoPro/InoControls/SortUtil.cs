using System;
using System.Collections;

namespace Inovance.InoPro.InoControls;

internal static class SortUtil
{
	private class DefaultComparer : IComparer
	{
		public int Compare(object x, object y)
		{
			return ((IComparable)x).CompareTo(y);
		}
	}

	internal static readonly IComparer DEFAULT_COMPARER = new DefaultComparer();

	private static bool InsertSort(ITreeTableNode node, IComparer comparer, int nStart, int nEnd)
	{
		bool result = false;
		if (nEnd > nStart)
		{
			for (int i = nStart + 1; i <= nEnd; i++)
			{
				int num = i;
				while (num > nStart && comparer.Compare(node.GetChild(num), node.GetChild(num - 1)) < 0)
				{
					node.SwapChildren(num, num - 1);
					result = true;
					num--;
				}
			}
		}
		return result;
	}

	internal static bool QuickSort(ITreeTableNode node, IComparer comparer, int start, int end)
	{
		bool flag = false;
		int num = start;
		int num2 = end;
		ITreeTableNode child = node.GetChild((start + end) / 2);
		while (true)
		{
			if (comparer.Compare(node.GetChild(num), child) < 0 && num < end)
			{
				num++;
				continue;
			}
			while (comparer.Compare(child, node.GetChild(num2)) < 0 && num2 > start)
			{
				num2--;
			}
			if (num <= num2)
			{
				if (num != num2 && comparer.Compare(node.GetChild(num), node.GetChild(num2)) != 0)
				{
					node.SwapChildren(num, num2);
					flag = true;
				}
				num++;
				num2--;
			}
			if (num > num2)
			{
				break;
			}
		}
		if (start < num2)
		{
			flag = ((num2 - start <= 10) ? (InsertSort(node, comparer, start, num2) || flag) : (QuickSort(node, comparer, start, num2) || flag));
		}
		if (num >= end)
		{
			return flag;
		}
		if (end - num > 10)
		{
			return QuickSort(node, comparer, num, end) || flag;
		}
		return InsertSort(node, comparer, num, end) || flag;
	}
}
