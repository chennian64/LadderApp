using System;
using System.Windows.Forms;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.ImplementationObject;

namespace _3S.CoDeSys.SFCEditor;

internal class ImplObjectFactoryEntry
{
	private IImplementationObjectFactory _factory;

	public IImplementationObjectFactory Factory => _factory;

	public string TypeGuidString => TypeGuid(((object)_factory).GetType()).ToString();

	public ImplObjectFactoryEntry(IImplementationObjectFactory factory)
	{
		_factory = factory;
	}

	public override string ToString()
	{
		return _factory.Name;
	}

	public static int FindLanguage(ComboBox combo, string stLanguageGuid)
	{
		if (stLanguageGuid != null && combo.Items.Count > 0)
		{
			for (int i = 0; i < combo.Items.Count; i++)
			{
				if (combo.Items[i] is ImplObjectFactoryEntry implObjectFactoryEntry && implObjectFactoryEntry.TypeGuidString == stLanguageGuid)
				{
					return i;
				}
			}
		}
		return -1;
	}

	public static Guid TypeGuid(Type type)
	{
		if (type.GetCustomAttributes(typeof(TypeGuidAttribute), inherit: false) is TypeGuidAttribute[] array && array.Length != 0)
		{
			return array[0].Guid;
		}
		return Guid.Empty;
	}
}
