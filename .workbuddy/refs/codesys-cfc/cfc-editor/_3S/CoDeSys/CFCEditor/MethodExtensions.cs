using System.Collections.Generic;
using System.Drawing;
using System.Linq;
using System.Text;
using System.Windows.Forms;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.PInvoke;

namespace _3S.CoDeSys.CFCEditor;

public static class MethodExtensions
{
	public static bool ChangeKey<TKey, TValue>(this IDictionary<TKey, TValue> dict, TKey oldKey, TKey newKey)
	{
		if (!dict.TryGetValue(oldKey, out var value))
		{
			return false;
		}
		dict.Remove(oldKey);
		dict[newKey] = value;
		return true;
	}

	public static IEnumerable<string> Split(this string str, int chunkSize)
	{
		List<string> list = new List<string>();
		string[] array = str.Split(' ');
		if (array != null && array.Length != 0)
		{
			StringBuilder stringBuilder = new StringBuilder();
			string[] array2 = array;
			foreach (string text in array2)
			{
				if (stringBuilder.Length > chunkSize)
				{
					list.Add(stringBuilder.ToString());
					stringBuilder.Clear();
				}
				stringBuilder.Append(text + " ");
			}
			if (stringBuilder.Length > 0)
			{
				list.Add(stringBuilder.ToString());
			}
		}
		return list;
	}

	public static Form CenterForm(this Form child, IWin32Window parent)
	{
		RECT rect = default(RECT);
		User32.GetWindowRect(parent.Handle, ref rect);
		int num = rect.right - rect.left;
		int num2 = rect.bottom - rect.top;
		child.StartPosition = FormStartPosition.Manual;
		child.Location = new Point(rect.left + (num - child.Width) / 2, rect.top + (num2 - child.Height) / 2);
		return child;
	}

	public static void CopyFrom(this ICFCModification to, ICFCModification from)
	{
		if (from != null)
		{
			to.Accepted = from.Accepted;
			to.Added = from.Added;
			to.Changed = from.Changed;
			to.Deleted = from.Deleted;
			to.DeletedAfter = from.DeletedAfter;
			to.DeletedBefore = from.DeletedBefore;
		}
	}

	public static bool SequenceContain<T>(this IEnumerable<T> target, IEnumerable<T> that)
	{
		IEnumerator<T> enumerator = target.GetEnumerator();
		IEnumerator<T> enumerator2 = that.GetEnumerator();
		bool flag = enumerator2.MoveNext();
		bool flag2 = enumerator.MoveNext();
		int num = 0;
		try
		{
			while (flag && flag2)
			{
				if (!EqualityComparer<T>.Default.Equals(enumerator.Current, enumerator2.Current))
				{
					if (num > 0)
					{
						enumerator2.Reset();
						enumerator2.MoveNext();
						num = 0;
					}
					flag2 = enumerator.MoveNext();
				}
				else
				{
					flag2 = enumerator.MoveNext();
					flag = enumerator2.MoveNext();
					num++;
				}
			}
			return num == that.Count();
		}
		finally
		{
			enumerator2.Dispose();
			enumerator.Dispose();
		}
	}
}
