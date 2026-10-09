using _3S.CoDeSys.ControlsContrib.Collections;

namespace Inovance.InoPro.InoControls.Collections;

public class TableColumnHeaderCollection : CollectionWithEvents
{
	public TableColumnHeader this[int nIndex]
	{
		get
		{
			return (TableColumnHeader)base.List[nIndex];
		}
		set
		{
			base.List[nIndex] = value;
		}
	}

	public virtual int Add(TableColumnHeader tvc)
	{
		return base.List.Add(tvc);
	}

	public virtual void AddRange(TableColumnHeaderCollection c)
	{
		foreach (TableColumnHeader item in c)
		{
			Add(item);
		}
	}

	public virtual bool Contains(TableColumnHeader tvc)
	{
		return base.List.Contains(tvc);
	}

	public virtual int IndexOf(TableColumnHeader tvc)
	{
		return base.List.IndexOf(tvc);
	}

	public virtual void Insert(int nIndex, TableColumnHeader tvc)
	{
		base.List.Insert(nIndex, tvc);
	}

	public virtual void InsertRange(int nIndex, TableColumnHeaderCollection c)
	{
		int num = 0;
		foreach (TableColumnHeader item in c)
		{
			Insert(nIndex + num, item);
			num++;
		}
	}

	public virtual void Remove(TableColumnHeader tvc)
	{
		base.List.Remove(tvc);
	}
}
