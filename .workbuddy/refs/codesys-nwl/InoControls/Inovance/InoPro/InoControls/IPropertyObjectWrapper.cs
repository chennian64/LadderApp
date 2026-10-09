using System.Collections;

namespace Inovance.InoPro.InoControls;

public interface IPropertyObjectWrapper
{
	ArrayList ArrayListObject { get; set; }

	object StandardObject { get; set; }

	ArrayList ConvertToArrayObject(object standardObject);

	object ConvertToStandardObject(ArrayList arrayObject);
}
