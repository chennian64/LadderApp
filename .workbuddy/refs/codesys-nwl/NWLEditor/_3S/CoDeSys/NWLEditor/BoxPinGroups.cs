using System;
using System.Collections;
using System.Collections.Generic;
using System.Linq;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

internal class BoxPinGroups : IEnumerable
{
	private LList<IPinGroup> _pinGroups = new LList<IPinGroup>();

	public IEnumerable<IPinGroup> AllPinGroups => _pinGroups;

	public IEnumerable<IPinGroup> NamedPinGroups => _pinGroups.OfType<NamedPinGroup>();

	public PrimaryPinGroup PrimaryPinGroup => _pinGroups.OfType<PrimaryPinGroup>().FirstOrDefault();

	public int TotalHeight => _pinGroups.Sum((IPinGroup p) => p.TotalHeight);

	public int TotalWidth => _pinGroups.Max((IPinGroup p) => p.TotalWidth);

	public IPinGroup this[int n] => _pinGroups[n];

	public OutputPin MainOutput => _pinGroups.SelectMany((IPinGroup pg) => pg.OutputPins).FirstOrDefault((OutputPin p) => p.MainOutputPin);

	public BoxPinGroups(PrimaryPinGroup primaryPinGroup)
	{
		_pinGroups.Add(primaryPinGroup);
	}

	public void AddPinGroup(IPinGroup pinGroup)
	{
		if (pinGroup is PrimaryPinGroup && PrimaryPinGroup != null)
		{
			throw new InvalidOperationException("Primary box pin group exists already");
		}
		if (GetPinGroup(pinGroup.Name) != null)
		{
			throw new InvalidOperationException($"The {pinGroup.Name} box pin group with exists already");
		}
		_pinGroups.Add(pinGroup);
	}

	public NamedPinGroup GetPinGroup(string stName)
	{
		return _pinGroups.OfType<NamedPinGroup>().FirstOrDefault((NamedPinGroup pg) => pg.Name.Equals(stName, StringComparison.OrdinalIgnoreCase));
	}

	public void RemovePinGroup(NamedPinGroup pinGroup)
	{
		_pinGroups.Remove(pinGroup);
	}

	public void RemovePinGroup(string stName)
	{
		NamedPinGroup pinGroup = GetPinGroup(stName);
		if (pinGroup != null)
		{
			RemovePinGroup(pinGroup);
		}
	}

	public void RemoveAllGroups()
	{
		_pinGroups.Clear();
	}

	public IEnumerator GetEnumerator()
	{
		return _pinGroups.GetEnumerator();
	}

	public AbstractPin FindPinByName(string stName)
	{
		AbstractPin result = null;
		IPinGroup pinGroup = _pinGroups.FirstOrDefault((IPinGroup pg) => pg.HasPin(stName));
		if (pinGroup != null)
		{
			result = pinGroup.GetPin(stName);
		}
		return result;
	}
}
