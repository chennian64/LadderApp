using System;

namespace Inovance.InoPro.InoControls;

public interface IPropertyItem : ICloneable
{
	PropertyAccess Access { get; set; }

	string Category { get; set; }

	object DataObject { get; set; }

	string Description { get; set; }

	ITreeTableViewEditorFactory EditorFactory { get; set; }

	Guid EditorGuid { get; set; }

	string LowerBound { get; set; }

	string Name { get; set; }

	IPropertyObjectWrapper ObjectWrapper { get; set; }

	ITreeTableViewRendererFactory RendererFactory { get; set; }

	Guid RendererGuid { get; set; }

	object Tag { get; set; }

	PropertyType Type { get; set; }

	string UpperBound { get; set; }
}
